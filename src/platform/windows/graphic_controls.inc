namespace Detail
{
	void TGraphicAccess::PrepareParent(TControl& C, TWinControl* Parent)
	{
		if (C.Windowless_ && Parent && !Parent->NativeState_->Graphics)
			Parent->NativeState_->Graphics = std::make_shared<TGraphicParentState>();
	}

	void TGraphicAccess::ParentChanged(TControl& C, TWinControl* Old)
	{
		if (!C.Windowless_)
			return;
		if (auto* Graphic = C.GraphicControl())
			Graphic->Graphic_->AccessibilityAdapter.reset();
		const auto Update = [&](TWinControl* Parent, bool Add)
		{
			if (!Parent)
				return;
			auto& State = *Parent->NativeState_->Graphics;
			if (Add)
				++State.Count;
			else
				--State.Count;
			++State.Revision;
			++Parent->Input_->Revision;
			if (Parent->Handle_ && !InvalidateRect(Parent->Handle_, nullptr, State.Count ? FALSE : TRUE))
				NativeError("Invalidate graphic parent");
		};
		Update(Old, false);
		Update(C.Parent_, true);
		if (Old)
		{
			TNativeAccessibilityAccess::RetireChildSource(*Old, TAccessibleReference{ TComponentRef<TComponent>(C), 0 });
			TAccessibilityAccess::Changed(*Old, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
		}
		if (C.Parent_)
		{
			if (auto* Graphic = C.GraphicControl())
				Project(*Graphic);
			TAccessibilityAccess::Changed(*C.Parent_, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
		}
	}

	bool TGraphicAccess::HasChildren(const TWinControl& C) noexcept
	{
		return C.NativeState_->Graphics && C.NativeState_->Graphics->Count != 0;
	}

	void TGraphicAccess::OrderChanged(TWinControl& Parent)
	{
		if (!HasChildren(Parent))
			return;
		++Parent.NativeState_->Graphics->Revision;
		TControlInputAccess::Retire(Parent, true, TControlInputRetirement::Pointer);
		if (Parent.Handle_ && !InvalidateRect(Parent.Handle_, nullptr, FALSE))
			NativeError("Invalidate graphic order");
	}

	void TGraphicAccess::Invalidate(TGraphicControl& C)
	{
		if (auto* Parent = C.Parent_; Parent && Parent->Handle_)
		{
			const auto B = C.NativeBounds_;
			const RECT R{ B.Left, B.Top, B.Left + B.Width, B.Top + B.Height };
			if (!InvalidateRect(Parent->Handle_, &R, FALSE))
				NativeError("Invalidate graphic bounds");
		}
	}

	void TGraphicAccess::Changed(TGraphicControl& C)
	{
		const bool Complete = C.IsConstructionComplete();
		const TComponentRef<TGraphicControl> Self(C);
		TControlInputAccess::Retire(C);
		if (Complete && !Self)
			return;
		if (auto* Parent = C.Parent_)
		{
			++Parent->NativeState_->Graphics->Revision;
			++Parent->Input_->Revision;
		}
		Invalidate(C);
		TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
	}

	void TGraphicAccess::PresentationChanged(TControl& C)
	{
		const auto Any = [](auto&& Self, const TControl& Item) -> bool
		{
			if (Item.Windowless_)
				return true;
			if (const auto* Parent = Item.WindowControl())
				for (auto* Child : Parent->Controls_)
					if (Self(Self, *Child))
						return true;
			return false;
		};
		if (!Any(Any, C))
			return;
		const auto Visit = [](auto&& Self, TControl& Item) -> void
		{
			if (auto* Graphic = Item.GraphicControl())
			{
				Changed(*Graphic);
				return;
			}
			auto* Parent = Item.WindowControl();
			if (!Parent)
				return;
			const TComponentRef<TWinControl> Host(*Parent);
			std::vector<TComponentRef<TControl>> Children;
			for (auto* Child : Parent->Controls_)
				Children.emplace_back(*Child);
			for (const auto& Child : Children)
			{
				if (!Host)
					return;
				if (auto* Live = Child.Get(); Live && Live->Parent_ == Host.Get())
					Self(Self, *Live);
			}
		};
		Visit(Visit, C);
	}

	std::optional<TPixelBounds> TGraphicAccess::Bounds(const TControl& C)
	{
		if (!C.Windowless_ || !C.Parent_ || !C.Parent_->Handle_)
			return {};
		return C.NativeBounds_;
	}

	std::shared_ptr<const TNativeAccessibleSourceAdapter>& TGraphicAccess::AccessibleAdapter(TGraphicControl& C)
	{
		return C.Graphic_->AccessibilityAdapter;
	}

	TAccessiblePartId TGraphicAccess::AccessiblePart(const TGraphicControl& C)
	{
		return C.GraphicPart_;
	}

	std::uint64_t TGraphicAccess::ParentGeneration(const TGraphicControl& C)
	{
		return C.ParentRevision_;
	}

	void TGraphicAccess::Initialize(TGraphicControl& C)
	{
		C.GraphicPart_ = TAccessibilityAccess::NewPartId(C);
		C.Windowless_ = true;
		C.Input_->ClickCapture = TClickCapture::AcquireOnPress;
	}
}

TGraphicControl::TGraphicControl(TConstructionKey Key, TAccessibleRole Role)
	: TControl(Key)
	, GraphicRole_(Role)
	, Graphic_(std::make_shared<Detail::TGraphicState>())
{
	Detail::TGraphicAccess::Initialize(*this);
}

TGraphicControl::~TGraphicControl() noexcept = default;

void TGraphicControl::Invalidate()
{
	CheckMutable();
	Detail::TGraphicAccess::Invalidate(*this);
}

void TGraphicControl::ApplyCaption(const std::wstring&)
{
	Detail::TGraphicAccess::Changed(*this);
}

void TGraphicControl::ApplyNativePixelBounds(TPixelBounds Bounds)
{
	Detail::TGraphicAccess::SetBounds(*this, Bounds);
}

void TGraphicControl::ApplyVisible(bool)
{
	Detail::TGraphicAccess::Changed(*this);
}

void TGraphicControl::ApplyEnabled(bool)
{
	Detail::TGraphicAccess::Changed(*this);
}

void TGraphicControl::PrepareControlDisposal() noexcept
{
}

const TClassIdentity& TGraphicControl::StaticIdentity()
{
	static const TClassIdentity Identity("TGraphicControl", &TControl::StaticIdentity(),
		[]
		{
			auto Traits = TControl::StaticIdentity().GetTraits();
			Traits.Visual = { true, false, false, true, false };
			Traits.Layout = { 63, true, true, true, false };
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TGraphicControl::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const std::array<TPropertyDescriptor, 0> Own{};
		const std::array<TPropertyAssignment, 0> Defaults{};
		return TClassDescriptor(StaticIdentity(), &TControl::StaticClass(), Detail::WithLayoutProperties<63>(Own), {}, TClassConstruction::Abstract,
			Detail::WithLayoutDefaults<63>(Defaults), {}, TVisualCapabilities{ true, false, false, true }, nullptr, nullptr, nullptr, {},
			Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TGraphicControl::GetClassIdentity() const
{
	return StaticIdentity();
}

TPaintBox::TPaintBox(TConstructionKey Key)
	: TGraphicControl(Key, TAccessibleRole::Pane)
	, Paint_(*this)
{
	SetBackgroundColor(TColorValue{ TParentColor{} });
	SetTextColor(TColorValue{ TParentColor{} });
	SetGeometry(TChildGeometry{ { 0, 0 }, 105, 105 });
}

TPaintBox::~TPaintBox() noexcept = default;

TEvent<TPaintEventArgs&>& TPaintBox::GetOnPaint() noexcept
{
	return Paint_;
}

void TPaintBox::Paint(TPaintCanvas& Canvas)
{
	if (GetMode() == TCreationMode::Design)
	{
		Canvas.Rectangle(Canvas.GetBounds(), TPenValue{ TSystemColor::Shadow, 0, TPenStyle::Dash, TPenMode::Copy },
			TBrushValue{ TParentColor{}, TBrushStyle::Clear });
		return;
	}
	if (!IsApplicationReady())
		return;
	TPaintEventArgs Args{ Canvas, Canvas.GetUpdateBounds() };
	Detail::ApplicationCallback(
		[&]
		{
			Paint_.Invoke(Args);
		});
}

std::optional<TContentColorDefaults> TPaintBox::GetContentColorDefaults() const
{
	return TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
}

const TClassIdentity& TPaintBox::StaticIdentity()
{
	static const TClassIdentity Identity("TPaintBox", &TGraphicControl::StaticIdentity(),
		[]
		{
			auto Traits = TGraphicControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 105, 105 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TPaintBox::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		auto Colors = MakeContentColorMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		for (auto& Default : Colors.Defaults)
			Default.Value = TColorValue{ TParentColor{} };
		Colors.Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 105, 105 } });
		const std::array Events{ MakeEvent<TPaintBox, &TPaintBox::GetOnPaint>(
			"OnPaint", L"Draw clipped client content using a borrowed paint-scoped canvas.")
				.WithCategory(TPropertyCategory::Appearance) };
		return TClassDescriptor(StaticIdentity(), &TGraphicControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TPaintBox,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave>(Events),
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups));
	}();
	return Type;
}

const TClassIdentity& TPaintBox::GetClassIdentity() const
{
	return StaticIdentity();
}

TBevel::TBevel(TConstructionKey Key)
	: TGraphicControl(Key, TAccessibleRole::Separator)
	, PaintEvent_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 50, 50 });
}

TBevel::~TBevel() noexcept = default;

TBevelShape TBevel::GetShape() const
{
	GetContext().CheckThread();
	return Shape_;
}

TBevelStyle TBevel::GetStyle() const
{
	GetContext().CheckThread();
	return Style_;
}

void TBevel::SetShape(TBevelShape Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > static_cast<unsigned>(TBevelShape::Spacer))
		throw std::invalid_argument("Unknown bevel shape.");
	if (Value == Shape_)
		return;
	if (StyleRevision_ == UINT64_MAX)
		throw std::overflow_error("Bevel revision exhausted.");
	Shape_ = Value;
	++StyleRevision_;
	Detail::TGraphicAccess::Changed(*this);
}

void TBevel::SetStyle(TBevelStyle Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > static_cast<unsigned>(TBevelStyle::Raised))
		throw std::invalid_argument("Unknown bevel style.");
	if (Value == Style_)
		return;
	if (StyleRevision_ == UINT64_MAX)
		throw std::overflow_error("Bevel revision exhausted.");
	Style_ = Value;
	++StyleRevision_;
	Detail::TGraphicAccess::Changed(*this);
}

void TBevel::Paint(TPaintCanvas& Canvas)
{
	Detail::TGraphicAccess::PaintBevel(*this, Canvas);
	if (GetMode() == TCreationMode::Runtime && IsApplicationReady())
	{
		TPaintEventArgs Args{ Canvas, Canvas.GetUpdateBounds() };
		PaintEvent_.Invoke(Args);
	}
}

namespace Detail
{
	struct TGraphicAccess::TBevelWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TBevel> Target;
		std::uint64_t Revision;
		std::int64_t Value;
		bool Shape;

		TBevelWrite(TBevel& C, std::int64_t V, bool S)
			: Target(C)
			, Revision(C.StyleRevision_)
			, Value(V)
			, Shape(S)
		{
			C.CheckMutable();
			if (V < 0 || V > (S ? 6 : 1))
				throw std::invalid_argument("Unknown bevel property value.");
			if (Revision == UINT64_MAX)
				throw std::overflow_error("Bevel revision exhausted.");
		}

		bool IsCurrent() const override
		{
			const auto* C = Target.Model();
			return C && C->StyleRevision_ == Revision;
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Model();
			if (Shape)
				C.Shape_ = static_cast<TBevelShape>(Value);
			else
				C.Style_ = static_cast<TBevelStyle>(Value);
			++C.StyleRevision_;
		}

		void Complete() override
		{
			if (auto* C = Target.Get())
				TGraphicAccess::Changed(*C);
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TGraphicAccess::PrepareShape(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TBevelWrite>(DescriptorReceiver<TBevel>(C), std::get<std::int64_t>(Values[0]), true);
	}

	std::unique_ptr<TPreparedPropertyWrite> TGraphicAccess::PrepareStyle(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TBevelWrite>(DescriptorReceiver<TBevel>(C), std::get<std::int64_t>(Values[0]), false);
	}
}

const TClassIdentity& TBevel::StaticIdentity()
{
	static const TClassIdentity Identity("TBevel", &TGraphicControl::StaticIdentity(),
		[]
		{
			auto Traits = TGraphicControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 50, 50 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TBevel::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = [](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TBevel>(C);
		};
		const TPropertyChoice ShapeChoices[]{ { std::int64_t{ 0 }, L"Box" }, { std::int64_t{ 1 }, L"Frame" },
			{ std::int64_t{ 2 }, L"TopLine", L"Top line" }, { std::int64_t{ 3 }, L"BottomLine", L"Bottom line" },
			{ std::int64_t{ 4 }, L"LeftLine", L"Left line" }, { std::int64_t{ 5 }, L"RightLine", L"Right line" }, { std::int64_t{ 6 }, L"Spacer" } };
		const TPropertyChoice StyleChoices[]{ { std::int64_t{ 0 }, L"Lowered" }, { std::int64_t{ 1 }, L"Raised" } };
		const std::array Properties{ TPropertyDescriptor(
										 "Shape", TValueKind::Integer,
										 [](const TComponent& C) -> TPropertyValue
										 {
											 return static_cast<std::int64_t>(Detail::DescriptorReceiver<TBevel>(C).GetShape());
										 },
										 [](TComponent& C, const TPropertyValue& V)
										 {
											 Detail::DescriptorReceiver<TBevel>(C).SetShape(static_cast<TBevelShape>(std::get<std::int64_t>(V)));
										 },
										 nullptr, TPropertyRole::PersistentValue,
										 [](const TPropertyValue& V)
										 {
											 const auto N = std::get<std::int64_t>(V);
											 if (N < 0 || N > 6)
												 throw std::invalid_argument("Unknown bevel shape.");
										 },
										 nullptr, Receiver, L"Border, edge line or empty spacing geometry.", ShapeChoices,
										 TReferenceLoadPhase::References, nullptr, Detail::TGraphicAccess::PrepareShape)
										 .WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"Style", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TBevel>(C).GetStyle());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TBevel>(C).SetStyle(static_cast<TBevelStyle>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					const auto N = std::get<std::int64_t>(V);
					if (N < 0 || N > 1)
						throw std::invalid_argument("Unknown bevel style.");
				},
				nullptr, Receiver, L"Raised or lowered highlight and shadow ordering.", StyleChoices, TReferenceLoadPhase::References, nullptr,
				Detail::TGraphicAccess::PrepareStyle)
				.WithCategory(TPropertyCategory::Appearance) };
		const std::array<TPropertyAssignment, 3> Defaults{ { { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 50, 50 } } },
			{ "Shape", std::int64_t{ 0 } }, { "Style", std::int64_t{ 0 } } } };
		return TClassDescriptor(StaticIdentity(), &TGraphicControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			Detail::ControlInputEvents<TBevel,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave>(std::array{
				MakeEvent<TBevel, &TBevel::GetOnPaint>("OnPaint", L"Paint over the bevel.").WithCategory(TPropertyCategory::Appearance) }),
			TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()));
	}();
	return Type;
}

const TClassIdentity& TBevel::GetClassIdentity() const
{
	return StaticIdentity();
}

namespace Detail
{
	void TGraphicAccess::Project(TGraphicControl& C)
	{
		const auto Dpi = TLayoutAccess::ProjectionDpi(C);
		if (!Dpi)
			return;
		C.ApplyNativePixelBounds(TLayoutAccess::EffectiveBounds(C, TLayoutAccess::ProjectGeometry(C, C.Geometry_, *Dpi)));
	}

	void TGraphicAccess::ParentPresented(TWinControl& Parent, TPresentationChangeFlags Flags)
	{
		if (!HasChildren(Parent))
			return;
		const TComponentRef<TWinControl> Self(Parent);
		std::vector<TComponentRef<TGraphicControl>> Children;
		for (auto* Child : Parent.Controls_)
			if (auto* C = Child->GraphicControl())
				Children.emplace_back(*C);
		for (const auto& Child : Children)
		{
			if (!Self)
				return;
			auto* C = Child.Get();
			if (!C || C->Parent_ != Self.Get())
				continue;
			if ((Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None && C->Align_ == TAlign::None)
				Project(*C);
			if (Child)
				Changed(*Child.Get());
		}
	}

	void TGraphicAccess::SetBounds(TGraphicControl& C, TPixelBounds Bounds)
	{
		if (C.NativeBounds_ == Bounds)
			return;
		const TComponentRef<TGraphicControl> Self(C);
		const bool SizeChanged = C.NativeBounds_.Width != Bounds.Width || C.NativeBounds_.Height != Bounds.Height;
		Invalidate(C);
		C.NativeBounds_ = Bounds;
		Changed(C);
		if (SizeChanged && Self && Self.Get()->NativeBounds_ == Bounds)
			TControlInputAccess::Resized(*Self.Get());
	}

	void TGraphicAccess::PaintBevel(const TBevel& C, TPaintCanvas& Canvas)
	{
		Canvas.State_->Check();
		if (C.Shape_ == TBevelShape::Spacer)
			return;
		RECT R{ 0, 0, C.NativeBounds_.Width, C.NativeBounds_.Height };
		const bool Raised = C.Style_ == TBevelStyle::Raised;
		UINT Edge = Raised ? BDR_RAISEDOUTER : BDR_SUNKENOUTER, Flags = BF_RECT;
		switch (C.Shape_)
		{
			case TBevelShape::Frame:
				Edge = Raised ? EDGE_BUMP : EDGE_ETCHED;
				break;
			case TBevelShape::TopLine:
				Flags = BF_TOP;
				Edge = Raised ? EDGE_BUMP : EDGE_ETCHED;
				break;
			case TBevelShape::BottomLine:
				Flags = BF_BOTTOM;
				Edge = Raised ? EDGE_BUMP : EDGE_ETCHED;
				break;
			case TBevelShape::LeftLine:
				Flags = BF_LEFT;
				Edge = Raised ? EDGE_BUMP : EDGE_ETCHED;
				break;
			case TBevelShape::RightLine:
				Flags = BF_RIGHT;
				Edge = Raised ? EDGE_BUMP : EDGE_ETCHED;
				break;
			default:
				break;
		}
		if (R.right && R.bottom && !DrawEdge(Canvas.State_->Dc, &R, Edge, Flags))
			NativeError("Paint bevel edge");
	}
}
