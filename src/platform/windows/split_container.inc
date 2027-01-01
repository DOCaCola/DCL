void TSplitContainer::ValidateChildParent(const TControl& Child, TWinControl* Parent) const
{
	if (Parent != this)
		throw std::invalid_argument("A split container panel stays with its container.");
	if (Child.GetOwner() != this || !Child.GetClassIdentity().IsA(TPanel::StaticIdentity()))
		throw std::invalid_argument("Parent the control to Panel1 or Panel2.");
}

TSplitContainer::TSplitContainer(TConstructionKey Key)
	: TCustomControl(Key)
	, Moving_(*this)
	, Moved_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 150, 100 });
	if (!IsLoading())
	{
		for (auto PanelName : { "Panel1", "Panel2" })
		{
			auto& Panel = Create<TPanel>();
			Panel.SetName(PanelName);
			Panel.SetParent(this);
		}
	}
}

void TSplitContainer::PrepareOwnedComponentAdoption(TComponent& Child)
{
	if (!Child.GetClassIdentity().IsA(TPanel::StaticIdentity()) || GetComponentCount() >= 2)
		throw std::invalid_argument("A split container owns its two panels. Add controls to a panel.");
}

void TSplitContainer::PrepareOwnedComponentRemoval(TComponent&)
{
	throw std::invalid_argument("The panels belong to the split container.");
}

TPanel& TSplitContainer::GetPanel1() const
{
	return static_cast<TPanel&>(GetComponent(0));
}

TPanel& TSplitContainer::GetPanel2() const
{
	return static_cast<TPanel&>(GetComponent(1));
}

const TClassIdentity& TSplitContainer::StaticIdentity()
{
	static const TClassIdentity Id("TSplitContainer", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, true };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 150, 100 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TSplitContainer::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TSplitContainer::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TSplitContainer;
		using A = Detail::TModernControlAccess;
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Caps = Layout.Capabilities;
		Caps.ManagesChildren = true;
		auto Props = Layout.Properties;
		auto Defaults = Layout.Defaults;
		Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 100 } });
		const std::array<TPropertyChoice, 2> OrientationChoices{ { { std::int64_t{ 0 }, L"Horizontal" }, { std::int64_t{ 1 }, L"Vertical" } } };
		const std::array<TPropertyChoice, 3> FixedChoices{ { { std::int64_t{ 0 }, L"None" }, { std::int64_t{ 1 }, L"Panel1" },
			{ std::int64_t{ 2 }, L"Panel2" } } };
		Props.push_back(A::Property<C, &C::Orientation_, &C::SetOrientation>(
			"Orientation", L"Direction of the divider.", Detail::ModernInteger<0, 1>, OrientationChoices)
				.WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("Orientation", static_cast<std::int64_t>(TSplitOrientation::Vertical));
		Props.push_back(A::Property<C, &C::SplitterDistance_, &C::SetSplitterDistance>(
			"SplitterDistance", L"Distance from the leading edge to the divider.", Detail::ModernInteger<0, INT_MAX>, {})
				.WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("SplitterDistance", static_cast<std::int64_t>(50));
		Props.push_back(A::Property<C, &C::SplitterWidth_, &C::SetSplitterWidth>(
			"SplitterWidth", L"Thickness of the divider.", Detail::ModernInteger<1, INT_MAX>, {})
				.WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("SplitterWidth", static_cast<std::int64_t>(4));
		Props.push_back(A::Property<C, &C::FixedPanel_, &C::SetFixedPanel>(
			"FixedPanel", L"Panel that keeps its size when the container resizes.", Detail::ModernInteger<0, 2>, FixedChoices)
				.WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("FixedPanel", static_cast<std::int64_t>(TFixedPanel::None));
		Props.push_back(A::Property<C, &C::Panel1MinSize_, &C::SetPanel1MinSize>(
			"Panel1MinSize", L"Minimum extent of the first panel.", Detail::ModernInteger<0, INT_MAX>, {})
				.WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("Panel1MinSize", static_cast<std::int64_t>(25));
		Props.push_back(A::Property<C, &C::Panel2MinSize_, &C::SetPanel2MinSize>(
			"Panel2MinSize", L"Minimum extent of the second panel.", Detail::ModernInteger<0, INT_MAX>, {})
				.WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("Panel2MinSize", static_cast<std::int64_t>(25));
		Props.push_back(MakeProperty<C, bool, &C::GetPanel1Collapsed, &C::SetPanel1Collapsed>("Panel1Collapsed", nullptr,
			TPropertyRole::PersistentValue, nullptr, L"Hide the first panel and give its space to the other panel.", {},
			[](TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Split = Detail::DescriptorReceiver<C>(Owner);
				return std::make_unique<Detail::TPreparedStoredField<TCollapsedPanel, ProjectCollapse>>(
					Split, Split.Collapsed_, Split.WithCollapse(TCollapsedPanel::First, std::get<bool>(Values.front())));
			}).WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("Panel1Collapsed", false);
		Props.push_back(MakeProperty<C, bool, &C::GetPanel2Collapsed, &C::SetPanel2Collapsed>("Panel2Collapsed", nullptr,
			TPropertyRole::PersistentValue, nullptr, L"Hide the second panel and give its space to the other panel.", {},
			[](TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Split = Detail::DescriptorReceiver<C>(Owner);
				return std::make_unique<Detail::TPreparedStoredField<TCollapsedPanel, ProjectCollapse>>(
					Split, Split.Collapsed_, Split.WithCollapse(TCollapsedPanel::Second, std::get<bool>(Values.front())));
			}).WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("Panel2Collapsed", false);
		Props.push_back(
			A::Property<C, &C::IsSplitterFixed_, &C::SetIsSplitterFixed>("IsSplitterFixed", L"Prevent the user from moving the divider.", nullptr, {})
				.WithCategory(TPropertyCategory::Layout));
		Defaults.emplace_back("IsSplitterFixed", false);
		return TClassDescriptor(
			StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnSplitterMoving>("OnSplitterMoving", L"While the divider moves. Set Cancel to refuse the move."),
				MakeEvent<C, &C::GetOnSplitterMoved>("OnSplitterMoved", L"After the divider moves to its new distance.") },
			TClassConstruction::Concrete, std::move(Defaults), {}, TVisualCapabilities{ true, true, false }, nullptr, nullptr,
			[](const TComponentGraphNode& Node, const TComponentGraphView& Graph)
			{
				if (std::get<bool>(Node.GetValue("Panel1Collapsed", "SplitContainer")) &&
					std::get<bool>(Node.GetValue("Panel2Collapsed", "SplitContainer")))
					throw TComponentGraphError(
						TComponentGraphErrorKind::Property, Node.Id, "Panel2Collapsed", "A split container cannot have both panels collapsed.");
				if (Node.Children.size() != 2 || Node.VisualChildren.size() != 2)
					throw TComponentGraphError(TComponentGraphErrorKind::Ownership, Node.Id, "components", "A split container has two owned panels.");
				for (auto Id : Node.Children)
				{
					const auto& Child = Graph.Find(Id);
					if (Child.Parent != Node.Id || !Child.RequireClass("SplitContainer").IsA(TPanel::StaticIdentity()))
						throw TComponentGraphError(
							TComponentGraphErrorKind::Ownership, Child.Id, "parent", "Both panels must be parented to their split container.");
				}
			},
			std::array<std::string_view, 1>{ "Caption" }, Caps);
	}();
	return Type;
}

int TSplitContainer::ResolveDistance(int Available) const
{
	std::int64_t Desired = Basis_ ? BasisDistance_ : SplitterDistance_;
	if (Basis_ && *Basis_ > 0)
	{
		if (FixedPanel_ == TFixedPanel::Panel2)
			Desired += static_cast<std::int64_t>(Available) - *Basis_;
		else if (FixedPanel_ == TFixedPanel::None)
			Desired = (Desired * Available + *Basis_ / 2) / *Basis_;
	}
	const int Low = std::min(Available, Panel1MinSize_);
	return static_cast<int>(std::clamp<std::int64_t>(Desired, Low, std::max(Low, Available - Panel2MinSize_)));
}

std::pair<std::optional<RECT>, std::optional<RECT>> TSplitContainer::ArrangePanels(RECT Area, TDpi Dpi, bool Measure)
{
	if (Collapsed_ == TCollapsedPanel::First)
		return { std::nullopt, Area };
	if (Collapsed_ == TCollapsedPanel::Second)
		return { Area, std::nullopt };
	const bool Vertical = Orientation_ == TSplitOrientation::Vertical;
	const int Extent = std::max(0L, Vertical ? Area.right - Area.left : Area.bottom - Area.top);
	const int LogicalExtent = PixelsToLogical(TPixelSize{ Extent, 0 }, Dpi).Width;
	const int Width = SplitterWidth_ >= LogicalExtent ? Extent : LogicalToPixels(TLogicalSize{ SplitterWidth_, 0 }, Dpi).Width;
	const int Free = PixelsToLogical(TPixelSize{ Extent - Width, 0 }, Dpi).Width;
	const int First = std::min(Extent - Width, LogicalToPixels(TLogicalSize{ PlaceDivider(Free, Measure), 0 }, Dpi).Width);
	auto Leading = Area, Trailing = Area;
	if (Vertical)
	{
		Leading.right = Leading.left + First;
		Trailing.left = Leading.right + Width;
	}
	else
	{
		Leading.bottom = Leading.top + First;
		Trailing.top = Leading.bottom + Width;
	}
	return { Leading, Trailing };
}

int TSplitContainer::PlaceDivider(int Available, bool Measure)
{
	const int Value = ResolveDistance(Available);
	if (!Measure)
	{
		if (!Basis_ && Available > 0)
		{
			Basis_ = Available;
			BasisDistance_ = SplitterDistance_;
		}
		if (!IsLoading() && GetMode() == TCreationMode::Runtime)
			SplitterDistance_ = Value;
		Available_ = Available;
		Current_ = Value;
	}
	return Value;
}

void TSplitContainer::Refresh()
{
	Basis_.reset();
	Relayout();
}

void TSplitContainer::Relayout()
{
	if (GetHandle())
	{
		Detail::TLayoutAccess::RequestProjection(*this);
		Detail::TLayoutAccess::Flush(*this);
		Invalidate();
	}
}

TSplitOrientation TSplitContainer::GetOrientation() const
{
	GetContext().CheckThread();
	return Orientation_;
}

void TSplitContainer::SetOrientation(TSplitOrientation Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 1>(static_cast<std::int64_t>(Value));
	if (Value == GetOrientation())
		return;
	SplitterDistance_ = GetSplitterDistance();
	Orientation_ = Value;
	Refresh();
}

int TSplitContainer::GetSplitterDistance() const
{
	GetContext().CheckThread();
	return GetHandle() && !Collapsed() ? ResolveDistance(Available_) : SplitterDistance_;
}

void TSplitContainer::SetSplitterDistance(int Value)
{
	CheckMutable();
	Detail::ModernInteger<0, INT_MAX>(static_cast<std::int64_t>(Value));
	if (Value == GetSplitterDistance())
		return;
	const int Before = GetSplitterDistance();
	SplitterDistance_ = Value;
	TComponentRef<TSplitContainer> Self(*this);
	Refresh();
	if (Self && IsApplicationReady() && GetSplitterDistance() != Before)
		Moved_.Invoke(GetSplitterDistance());
}

int TSplitContainer::GetSplitterWidth() const
{
	GetContext().CheckThread();
	return SplitterWidth_;
}

void TSplitContainer::SetSplitterWidth(int Value)
{
	CheckMutable();
	Detail::ModernInteger<1, INT_MAX>(static_cast<std::int64_t>(Value));
	if (Value == GetSplitterWidth())
		return;
	SplitterDistance_ = GetSplitterDistance();
	SplitterWidth_ = Value;
	Refresh();
}

TFixedPanel TSplitContainer::GetFixedPanel() const
{
	GetContext().CheckThread();
	return FixedPanel_;
}

void TSplitContainer::SetFixedPanel(TFixedPanel Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 2>(static_cast<std::int64_t>(Value));
	if (Value == GetFixedPanel())
		return;
	SplitterDistance_ = GetSplitterDistance();
	FixedPanel_ = Value;
	Refresh();
}

int TSplitContainer::GetPanel1MinSize() const
{
	GetContext().CheckThread();
	return Panel1MinSize_;
}

void TSplitContainer::SetPanel1MinSize(int Value)
{
	CheckMutable();
	Detail::ModernInteger<0, INT_MAX>(static_cast<std::int64_t>(Value));
	if (Value == GetPanel1MinSize())
		return;
	SplitterDistance_ = GetSplitterDistance();
	Panel1MinSize_ = Value;
	Refresh();
}

int TSplitContainer::GetPanel2MinSize() const
{
	GetContext().CheckThread();
	return Panel2MinSize_;
}

void TSplitContainer::SetPanel2MinSize(int Value)
{
	CheckMutable();
	Detail::ModernInteger<0, INT_MAX>(static_cast<std::int64_t>(Value));
	if (Value == GetPanel2MinSize())
		return;
	SplitterDistance_ = GetSplitterDistance();
	Panel2MinSize_ = Value;
	Refresh();
}

bool TSplitContainer::GetPanel1Collapsed() const
{
	GetContext().CheckThread();
	return Collapsed_ == TCollapsedPanel::First;
}

void TSplitContainer::SetPanel1Collapsed(bool Value)
{
	SetCollapsed(TCollapsedPanel::First, Value);
}

bool TSplitContainer::GetPanel2Collapsed() const
{
	GetContext().CheckThread();
	return Collapsed_ == TCollapsedPanel::Second;
}

void TSplitContainer::SetPanel2Collapsed(bool Value)
{
	SetCollapsed(TCollapsedPanel::Second, Value);
}

TSplitContainer::TCollapsedPanel TSplitContainer::WithCollapse(TCollapsedPanel Panel, bool Value) const
{
	if (Value)
		return Panel;
	return Collapsed_ == Panel ? TCollapsedPanel::None : Collapsed_;
}

void TSplitContainer::SetCollapsed(TCollapsedPanel Panel, bool Value)
{
	CheckMutable();
	const auto Next = WithCollapse(Panel, Value);
	if (Next == Collapsed_)
		return;
	Collapsed_ = Next;
	ProjectCollapse(*this);
}

bool TSplitContainer::PresentsChild(const TWinControl& Child) const
{
	return !Collapsed() || &Child != (Collapsed_ == TCollapsedPanel::First ? &GetPanel1() : &GetPanel2());
}

bool TSplitContainer::EffectiveTabStop() const
{
	return !Collapsed() && GetTabStop();
}

void TSplitContainer::ProjectCollapse(TComponent& Owner)
{
	auto& Split = static_cast<TSplitContainer&>(Owner);
	// Resizing a single visible panel does not change the stored divider distance.
	Split.Basis_.reset();
	const auto Window = Split.GetHandle();
	if (!Window)
		return;
	TDispatchScope Dispatch(Split.GetContext());
	Detail::TAccessiblePublicationBatch Batch(Split.GetContext());
	const TComponentRef<TSplitContainer> Self(Split);
	const auto State = Split.Collapsed_;
	const auto Current = [&]
	{
		return Self && Split.GetHandle() == Window && Split.Collapsed_ == State;
	};
	Split.CancelInteraction();
	if (!Current())
		return;
	Detail::TControlAccess::RefreshTabStop(Split);
	if (!Current())
		return;
	auto& First = Split.GetPanel1();
	auto& Second = Split.GetPanel2();
	auto& Shown = State == TCollapsedPanel::First ? Second : First;
	auto& Other = State == TCollapsedPanel::First ? First : Second;
	Detail::TControlAccess::RefreshVisibility(Shown);
	if (!Current())
		return;
	const auto Focused = GetFocus();
	if (Split.Collapsed() && Split.IsApplicationReady() && Detail::TFormAccess::Input(Split) && Focused &&
		(Focused == Window || Focused == Other.GetHandle() || IsChild(Other.GetHandle(), Focused)))
	{
		using A = Detail::TFormAccess;
		auto Target = A::NextTabStop(Split, nullptr, false, &Other);
		if (!Target)
		{
			auto& Form = *A::Physical(Split);
			Target = A::NextTabStop(Form, Window, false, &Split);
			if (!Target)
				Target = Form.GetHandle();
		}
		A::Focus(Split, Target);
		if (!Current())
			return;
	}
	Detail::TControlAccess::RefreshVisibility(Other);
	if (!Current())
		return;
	Split.Relayout();
	if (Current())
		Detail::NativeAccessibleSubtreeChanged(Split);
}

bool TSplitContainer::GetIsSplitterFixed() const
{
	GetContext().CheckThread();
	return IsSplitterFixed_;
}

void TSplitContainer::SetIsSplitterFixed(bool Value)
{
	CheckMutable();
	if (Value == GetIsSplitterFixed())
		return;
	SplitterDistance_ = GetSplitterDistance();
	IsSplitterFixed_ = Value;
	Refresh();
	if (Value)
		CancelInteraction();
}

RECT TSplitContainer::DividerBounds() const
{
	if (Collapsed())
		return {};
	const auto First = GetPanel1().GetNativeBounds(), Second = GetPanel2().GetNativeBounds();
	if (!First || !Second)
		return {};
	RECT Divider{ First->Left, First->Top, First->Left + First->Width, First->Top + First->Height };
	if (Orientation_ == TSplitOrientation::Vertical)
	{
		Divider.left = Divider.right;
		Divider.right = Second->Left;
	}
	else
	{
		Divider.top = Divider.bottom;
		Divider.bottom = Second->Top;
	}
	return Divider;
}

bool TSplitContainer::DividerAt(TPixelPoint Point) const
{
	const auto Divider = DividerBounds();
	return PtInRect(&Divider, { Point.X, Point.Y });
}

HCURSOR TSplitContainer::GetClientCursor() const
{
	const auto Position = GetMessagePos();
	POINT Point{ GET_X_LPARAM(Position), GET_Y_LPARAM(Position) };
	ScreenToClient(GetHandle(), &Point);
	if (IsSplitterFixed_ || !DividerAt({ Point.x, Point.y }))
		return nullptr;
	return LoadCursorW(nullptr, Orientation_ == TSplitOrientation::Vertical ? IDC_SIZEWE : IDC_SIZENS);
}

UINT TSplitContainer::GetDialogCode() const
{
	return IsSplitterFixed_ || Collapsed() ? 0 : DLGC_WANTARROWS | (Preview_ ? DLGC_WANTALLKEYS : 0);
}

void TSplitContainer::ReleaseInteraction()
{
	GrabOffset_.reset();
	Preview_.reset();
	Detail::TSplitterAccess::HideIndicator(Indicator_);
}

void TSplitContainer::CancelInteraction()
{
	const auto Window = GetHandle();
	const bool Captured = GrabOffset_ && GetCapture() == Window;
	ReleaseInteraction();
	if (Captured && GetCapture() == Window)
		ReleaseCapture();
}

void TSplitContainer::PreviewDistance(int Value)
{
	const auto Limit = [&](int Distance)
	{
		const int Low = std::min(Available_, Panel1MinSize_);
		return std::clamp(Distance, Low, std::max(Low, Available_ - Panel2MinSize_));
	};
	TSplitterMovingArgs Args{ Limit(Value) };
	if (Args.Distance == Preview_)
		return;
	TComponentRef<TSplitContainer> Self(*this);
	Moving_.Invoke(Args);
	if (!Self || IsSplitterFixed_ || !Preview_)
		return;
	if (Args.Cancel)
	{
		CancelInteraction();
		return;
	}
	const int Distance = Limit(Args.Distance);
	Preview_ = Distance;
	auto Rect = DividerBounds();
	const int Offset =
		LogicalToPixels(TLogicalSize{ Distance, 0 }, *GetWindowDpi()).Width - LogicalToPixels(TLogicalSize{ Current_, 0 }, *GetWindowDpi()).Width;
	const bool Vertical = Orientation_ == TSplitOrientation::Vertical;
	OffsetRect(&Rect, Vertical ? Offset : 0, Vertical ? 0 : Offset);
	Detail::TSplitterAccess::ShowIndicator(Indicator_, *this, GetHandle(), Rect, TResizeStyle::Pattern);
}

void TSplitContainer::CommitPreview()
{
	const int Distance = *Preview_;
	TComponentRef<TSplitContainer> Self(*this);
	CancelInteraction();
	if (Self)
	{
		Detail::TLayoutAccess::TDragLayout Layout(*this);
		SetSplitterDistance(Distance);
		if (Self)
			Detail::TLayoutAccess::PaintPending(GetHandle());
	}
}

bool TSplitContainer::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_KILLFOCUS && Preview_ && !GrabOffset_)
		ReleaseInteraction();
	return TCustomControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TSplitContainer::Input(const TCustomInput& V)
{
	if (Collapsed() || IsSplitterFixed_ || !IsApplicationReady())
		return false;
	const bool Vertical = Orientation_ == TSplitOrientation::Vertical;
	const auto Insets = GetPadding();
	const int Point =
		MulDiv(Vertical ? V.ClientPosition.X : V.ClientPosition.Y, 96, GetDpiForWindow(GetHandle())) - (Vertical ? Insets.Left : Insets.Top);
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left && DividerAt(V.ClientPosition))
	{
		const TComponentRef<TSplitContainer> Self(*this);
		Detail::TFormAccess::Focus(*this, GetHandle());
		if (!Self || Collapsed() || IsSplitterFixed_)
			return true;
		Preview_ = Current_;
		GrabOffset_ = Point - Current_;
		Detail::CaptureGesture(GetHandle());
		Detail::TSplitterAccess::ShowIndicator(Indicator_, *this, GetHandle(), DividerBounds(), TResizeStyle::Pattern);
		return true;
	}
	if (Preview_ && (V.Kind == TCustomInputKind::Cancel || (V.Kind == TCustomInputKind::KeyDown && V.Key == VK_ESCAPE)))
	{
		CancelInteraction();
		return true;
	}
	if (GrabOffset_ && (V.Kind == TCustomInputKind::PointerMove || (V.Kind == TCustomInputKind::PointerUp && V.Button == TPointerButton::Left)))
	{
		TComponentRef<TSplitContainer> Self(*this);
		PreviewDistance(Point - *GrabOffset_);
		if (Self && GrabOffset_ && V.Kind == TCustomInputKind::PointerUp)
			CommitPreview();
		return true;
	}
	const unsigned Previous = Vertical ? VK_LEFT : VK_UP, Next = Vertical ? VK_RIGHT : VK_DOWN;
	if (!GrabOffset_ && (V.Key == Previous || V.Key == Next))
	{
		if (V.Kind == TCustomInputKind::KeyDown)
		{
			if (!Preview_)
				Preview_ = Current_;
			PreviewDistance(*Preview_ + (V.Key == Previous ? -1 : 1));
			return true;
		}
		if (V.Kind == TCustomInputKind::KeyUp && Preview_)
		{
			CommitPreview();
			return true;
		}
	}
	return false;
}
