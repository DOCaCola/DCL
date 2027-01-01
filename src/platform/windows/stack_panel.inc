namespace
{
	constexpr std::array HorizontalPositions{ L"Default", L"Left", L"Center", L"Right", L"Fill" };
	constexpr std::array VerticalPositions{ L"Default", L"Top", L"Center", L"Bottom", L"Fill" };

	auto PositioningChoices(const std::array<const wchar_t*, 5>& Names)
	{
		std::array<TPropertyChoice, 5> Values;
		for (std::size_t Index = 0; Index < Names.size(); ++Index)
			Values[Index] = TPropertyChoice{ static_cast<std::int64_t>(Index), Names[Index] };
		return Values;
	}
}

void TStackPanel::PrepareChildPlacement(const TControl& Child, Detail::TChildPlacement& Placement) const
{
	if (!Child.GetParent())
	{
		Placement.Horizontal = Child.StackHorizontal_;
		Placement.Vertical = Child.StackVertical_;
	}
}

TStackPanel::TStackPanel(TConstructionKey Key)
	: TPanel(Key)
{
	InitializeShowCaption(false);
	SetGeometry(TChildGeometry{ { 0, 0 }, 185, 200 });
}

const TClassIdentity& TStackPanel::StaticIdentity()
{
	static const TClassIdentity Id("TStackPanel", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, true };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 185, 200 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TStackPanel::GetClassIdentity() const
{
	return StaticIdentity();
}

TStackOrientation TStackPanel::GetOrientation() const
{
	GetContext().CheckThread();
	return Orientation_;
}

void TStackPanel::SetOrientation(TStackOrientation Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 1>(static_cast<std::int64_t>(Value));
	Detail::ChangePanelValue<TStackPanel, &TStackPanel::Orientation_>(*this, Value);
}

int TStackPanel::GetSpacing() const
{
	GetContext().CheckThread();
	return Spacing_;
}

void TStackPanel::SetSpacing(int Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 2147483647>(static_cast<std::int64_t>(Value));
	Detail::ChangePanelValue<TStackPanel, &TStackPanel::Spacing_>(*this, Value);
}

TStackHorizontalPosition TStackPanel::GetHorizontalPositioning() const
{
	GetContext().CheckThread();
	return HorizontalPositioning_;
}

void TStackPanel::SetHorizontalPositioning(TStackHorizontalPosition Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 4>(static_cast<std::int64_t>(Value));
	Detail::ChangePanelValue<TStackPanel, &TStackPanel::HorizontalPositioning_>(*this, Value);
}

TStackVerticalPosition TStackPanel::GetVerticalPositioning() const
{
	GetContext().CheckThread();
	return VerticalPositioning_;
}

void TStackPanel::SetVerticalPositioning(TStackVerticalPosition Value)
{
	CheckMutable();
	Detail::ModernInteger<1, 4>(static_cast<std::int64_t>(Value));
	Detail::ChangePanelValue<TStackPanel, &TStackPanel::VerticalPositioning_>(*this, Value);
}

TStackHorizontalPosition TStackPanel::GetControlHorizontalPositioning(const TControl& Child) const
{
	if (Child.GetParent() != this)
		throw std::invalid_argument("Stack positioning requires a child of this panel.");
	return Child.StackHorizontal_;
}

void TStackPanel::SetControlHorizontalPositioning(TControl& Child, TStackHorizontalPosition Value)
{
	CheckMutable();
	(void)GetControlHorizontalPositioning(Child);
	Detail::ModernInteger<0, 4>(static_cast<std::int64_t>(Value));
	Detail::ChangePanelValue<TControl, &TControl::StackHorizontal_>(Child, Value);
}

TStackVerticalPosition TStackPanel::GetControlVerticalPositioning(const TControl& Child) const
{
	if (Child.GetParent() != this)
		throw std::invalid_argument("Stack positioning requires a child of this panel.");
	return Child.StackVertical_;
}

void TStackPanel::SetControlVerticalPositioning(TControl& Child, TStackVerticalPosition Value)
{
	CheckMutable();
	(void)GetControlVerticalPositioning(Child);
	Detail::ModernInteger<0, 4>(static_cast<std::int64_t>(Value));
	Detail::ChangePanelValue<TControl, &TControl::StackVertical_>(Child, Value);
}

void TStackPanel::Refresh()
{
	Detail::TLayoutAccess::ChangePublished(*this);
}

const TClassDescriptor& TStackPanel::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto HorizontalPositioningChoices = PositioningChoices(HorizontalPositions);
		const auto VerticalPositioningChoices = PositioningChoices(VerticalPositions);
		const std::array StackOrientationChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Vertical" },
			TPropertyChoice{ std::int64_t{ 1 }, L"Horizontal" } };
		using C = TStackPanel;
		auto Layout = TPanel::StaticClass().GetLayoutCapabilities();
		Layout.ManagesChildren = true;
		return TClassDescriptor(StaticIdentity(), &TPanel::StaticClass(),
			{ Detail::TModernControlAccess::Property<C, &C::Orientation_, &C::SetOrientation>(
				  "Orientation", L"Direction of the stack.", Detail::ModernInteger<0, 1>, std::span(StackOrientationChoices).subspan(0)),
				Detail::TModernControlAccess::Property<C, &C::Spacing_, &C::SetSpacing>(
					"Spacing", L"Space between successive controls in logical pixels.", Detail::ModernInteger<0, 2147483647>, {}),
				Detail::TModernControlAccess::Property<C, &C::HorizontalPositioning_, &C::SetHorizontalPositioning>("HorizontalPositioning",
					L"Horizontal position within a vertical stack.", Detail::ModernInteger<1, 4>, std::span(HorizontalPositioningChoices).subspan(1)),
				Detail::TModernControlAccess::Property<C, &C::VerticalPositioning_, &C::SetVerticalPositioning>("VerticalPositioning",
					L"Vertical position within a horizontal stack.", Detail::ModernInteger<1, 4>, std::span(VerticalPositioningChoices).subspan(1)) },
			{}, TClassConstruction::Concrete,
			{ { "Orientation", std::int64_t{ 0 } }, { "Spacing", std::int64_t{ 2 } }, { "HorizontalPositioning", std::int64_t{ 1 } },
				{ "VerticalPositioning", std::int64_t{ 2 } }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 185, 200 } } },
				{ "ShowCaption", false } },
			{}, {}, nullptr, nullptr, nullptr, {}, Layout, {}, {}, &ChildPlacement());
	}();
	return Type;
}

std::vector<TPropertyAssignment> TStackPanel::SaveChildPlacement(const TControl& Child) const
{
	return { { "ControlHorizontalPositioning", static_cast<std::int64_t>(GetControlHorizontalPositioning(Child)) },
		{ "ControlVerticalPositioning", static_cast<std::int64_t>(GetControlVerticalPositioning(Child)) } };
}

void TStackPanel::RestoreChildPlacement(TControl& Child, std::span<const TPropertyAssignment> Placement)
{
	SetControlHorizontalPositioning(Child, static_cast<TStackHorizontalPosition>(std::get<std::int64_t>(Placement[0].Value)));
	SetControlVerticalPositioning(Child, static_cast<TStackVerticalPosition>(std::get<std::int64_t>(Placement[1].Value)));
}

const TClassDescriptor& TStackPanel::ChildPlacement()
{
	static const TClassIdentity Id("TStackChildPlacement", nullptr);
	static const TClassDescriptor Type = []
	{
		const auto HorizontalPositioningChoices = PositioningChoices(HorizontalPositions);
		const auto VerticalPositioningChoices = PositioningChoices(VerticalPositions);
		auto Property = []<auto Field>(std::string_view Name, std::span<const TPropertyChoice> Choices)
		{
			using V = std::remove_cvref_t<decltype(std::declval<TControl&>().*Field)>;
			return TPropertyDescriptor(
				Name, TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TControl>(O).*Field);
				},
				[](TComponent& O, const TPropertyValue& Value)
				{
					auto& Child = Detail::DescriptorReceiver<TControl>(O);
					if (const auto* Parent = Child.GetParent();
						Parent ? !Parent->GetClassIdentity().IsA(TStackPanel::StaticIdentity()) : !Child.IsLoading())
						throw std::invalid_argument("Stack positioning requires a stack panel parent.");
					Detail::ChangePanelValue<TControl, Field>(Child, static_cast<V>(std::get<std::int64_t>(Value)));
				},
				nullptr, TPropertyRole::PersistentValue, Detail::ModernInteger<0, 4>, nullptr,
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<TControl>(O);
				},
				L"Override this child's position across the stack.", Choices, TReferenceLoadPhase::References, nullptr,
				Detail::TPanelWrite<TControl, Field>::Prepare)
				.WithCompiledRead("Dcl::TCompiledFormReads::" + std::string(Name))
				.WithCompiledWrite(TCompiledFormWrite::Operation)
				.WithCategory(TPropertyCategory::Layout);
		};
		return TClassDescriptor(Id, nullptr,
			{ Property.template operator()<&TControl::StackHorizontal_>("ControlHorizontalPositioning", HorizontalPositioningChoices),
				Property.template operator()<&TControl::StackVertical_>("ControlVerticalPositioning", VerticalPositioningChoices) },
			{}, TClassConstruction::Abstract,
			{ { "ControlHorizontalPositioning", std::int64_t{ 0 } }, { "ControlVerticalPositioning", std::int64_t{ 0 } } });
	}();
	return Type;
}

std::size_t TStackPanel::InsertionIndex(TPixelPoint Point, const TControl* Moving) const
{
	const bool Vertical = GetOrientation() == TStackOrientation::Vertical;
	std::size_t Index = 0;
	for (std::size_t I = 0; I < GetControlCount(); ++I)
	{
		const auto& Child = GetControl(I);
		if (&Child == Moving)
			continue;
		if (const auto B = Child.GetNativeBounds(); B && Detail::TLayoutAccess::LayoutVisible(Child))
		{
			if (Vertical ? Point.Y < B->Top + B->Height / 2 : Point.X < B->Left + B->Width / 2)
				break;
		}
		++Index;
	}
	return Index;
}

int TCompiledFormReads::ControlHorizontalPositioning(const TControl& Child)
{
	return static_cast<int>(Child.StackHorizontal_);
}

int TCompiledFormReads::ControlVerticalPositioning(const TControl& Child)
{
	return static_cast<int>(Child.StackVertical_);
}

void TCompiledFormWrites::ControlHorizontalPositioning(TControl& Child, std::int64_t Value)
{
	Detail::ChangePanelValue<TControl, &TControl::StackHorizontal_>(Child, static_cast<TStackHorizontalPosition>(Value));
}

void TCompiledFormWrites::ControlVerticalPositioning(TControl& Child, std::int64_t Value)
{
	Detail::ChangePanelValue<TControl, &TControl::StackVertical_>(Child, static_cast<TStackVerticalPosition>(Value));
}
