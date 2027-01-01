namespace Detail
{
	template<class C, auto Member, auto Fits = nullptr>
	struct TPanelWrite final : TPreparedPropertyWrite
	{
		using V = std::remove_cvref_t<decltype(std::declval<C>().*Member)>;
		TPropertyReceiver<C> Target;
		V Before, After;
		TLayoutAccess::TPreparedChange Layout;

		TPanelWrite(C& Owner, V Value)
			: Target(Owner)
			, Before(Owner.*Member)
			, After(std::move(Value))
			, Layout(TLayoutAccess::PrepareChange(Owner))
		{
			if constexpr (!std::is_same_v<decltype(Fits), std::nullptr_t>)
			{
				if (!Fits(Owner, After))
					throw std::invalid_argument("An occupied grid cell extends beyond the new tracks.");
			}
		}

		bool IsCurrent() const override
		{
			if (!Target.Model() || Target.Model()->*Member != Before || !Layout.IsCurrent())
				return false;
			if constexpr (!std::is_same_v<decltype(Fits), std::nullptr_t>)
				return Fits(*Target.Model(), After);
			else
				return true;
		}

		void Publish() noexcept override
		{
			Layout.Install();
			std::swap(Target.Model()->*Member, After);
		}

		void Complete() override
		{
			if (!Target)
				return;
			TLayoutAccess::ChangePublished(*Target.Get());
			// A panel paints its frame and caption itself.
			if constexpr (std::is_base_of_v<TPanel, C>)
			{
				if (Target && Target.Get()->GetHandle())
					InvalidateRect(Target.Get()->GetHandle(), nullptr, TRUE);
			}
		}

		static std::unique_ptr<TPreparedPropertyWrite> Prepare(
			TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> Value)
		{
			if constexpr (std::is_enum_v<V> || std::is_same_v<V, int>)
				return std::make_unique<TPanelWrite>(DescriptorReceiver<C>(Owner), static_cast<V>(std::get<std::int64_t>(Value.front())));
			else
				return std::make_unique<TPanelWrite>(DescriptorReceiver<C>(Owner), std::get<V>(Value.front()));
		}
	};

	template<class C, auto Member, class V>
	void ChangePanelValue(C& Panel, V Value)
	{
		if (Panel.*Member == Value)
			return;
		TPanelWrite<C, Member> Write(Panel, std::move(Value));
		Write.Publish();
		Write.Complete();
	}
} // namespace Detail

bool TPanel::GetFullRepaint() const
{
	GetContext().CheckThread();
	return FullRepaint_;
}

void TPanel::SetFullRepaint(bool Value)
{
	CheckMutable();
	FullRepaint_ = Value;
}

TPanelBevel TPanel::GetBevelOuter() const
{
	GetContext().CheckThread();
	return BevelOuter_;
}

void TPanel::SetBevelOuter(TPanelBevel Value)
{
	CheckMutable();
	if (Value < TPanelBevel::None || Value > TPanelBevel::Raised)
		throw std::invalid_argument("Unknown panel bevel.");
	Detail::ChangePanelValue<TPanel, &TPanel::BevelOuter_>(*this, Value);
}

TPanelBevel TPanel::GetBevelInner() const
{
	GetContext().CheckThread();
	return BevelInner_;
}

void TPanel::SetBevelInner(TPanelBevel Value)
{
	CheckMutable();
	if (Value < TPanelBevel::None || Value > TPanelBevel::Raised)
		throw std::invalid_argument("Unknown panel bevel.");
	Detail::ChangePanelValue<TPanel, &TPanel::BevelInner_>(*this, Value);
}

int TPanel::GetBevelWidth() const
{
	GetContext().CheckThread();
	return BevelWidth_;
}

void TPanel::SetBevelWidth(int Value)
{
	CheckMutable();
	if (Value < 1 || Value > 32767)
		throw std::out_of_range("BevelWidth must be in 1..32767.");
	Detail::ChangePanelValue<TPanel, &TPanel::BevelWidth_>(*this, Value);
}

bool TPanel::GetShowCaption() const
{
	GetContext().CheckThread();
	return ShowCaption_;
}

void TPanel::SetShowCaption(bool Value)
{
	CheckMutable();
	Detail::ChangePanelValue<TPanel, &TPanel::ShowCaption_>(*this, Value);
}

void TPanel::ApplyCaption(const std::wstring& Value)
{
	TWinControl::ApplyCaption(Value);
	if (ShowCaption_ && GetHandle() && !InvalidateRect(GetHandle(), nullptr, TRUE))
		NativeError("Panel caption repaint");
}

TFlowPanel::TFlowPanel(TConstructionKey Key)
	: TPanel(Key)
{
}

TFlowStyle TFlowPanel::GetFlowStyle() const
{
	GetContext().CheckThread();
	return FlowStyle_;
}

void TFlowPanel::SetFlowStyle(TFlowStyle Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > 7)
		throw std::invalid_argument("Unknown flow direction.");
	Detail::ChangePanelValue<TFlowPanel, &TFlowPanel::FlowStyle_>(*this, Value);
}

bool TFlowPanel::GetAutoWrap() const
{
	GetContext().CheckThread();
	return AutoWrap_;
}

void TFlowPanel::SetAutoWrap(bool Value)
{
	CheckMutable();
	Detail::ChangePanelValue<TFlowPanel, &TFlowPanel::AutoWrap_>(*this, Value);
}

std::size_t TFlowPanel::InsertionIndex(TPixelPoint Point, const TControl* Moving) const
{
	const auto Direction = static_cast<unsigned>(GetFlowStyle());
	const bool Vertical = Direction >= 4;
	const int MajorSign = Direction & 1 ? -1 : 1;
	const int CrossSign = Direction & 2 ? -1 : 1;
	const auto Major = (Vertical ? Point.Y : Point.X) * std::int64_t{ MajorSign };
	const auto Cross = (Vertical ? Point.X : Point.Y) * std::int64_t{ CrossSign };
	std::size_t Index = 0;
	for (std::size_t I = 0; I < GetControlCount(); ++I)
	{
		const auto& Child = GetControl(I);
		if (&Child == Moving)
			continue;
		if (const auto B = Child.GetNativeBounds(); B && Detail::TLayoutAccess::LayoutVisible(Child))
		{
			const auto Start = Vertical ? B->Top : B->Left;
			const auto Extent = Vertical ? B->Height : B->Width;
			const auto Near = Vertical ? B->Left : B->Top;
			const auto Far = Near + (Vertical ? B->Width : B->Height);
			const auto First = CrossSign > 0 ? Near : -Far;
			const auto Last = CrossSign > 0 ? Far : -Near;
			if (Cross < First || (Cross < Last && Major < (Start + Extent / 2) * std::int64_t{ MajorSign }))
				break;
		}
		++Index;
	}
	return Index;
}

const TClassIdentity& TFlowPanel::StaticIdentity()
{
	static const TClassIdentity Identity("TFlowPanel", &TPanel::StaticIdentity(),
		[]
		{
			auto Traits = TPanel::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, true };
			return Traits;
		}());
	return Identity;
}

const TClassIdentity& TFlowPanel::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TFlowPanel::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TFlowPanel;
		const std::array Labels{ L"LeftRightTopBottom", L"RightLeftTopBottom", L"LeftRightBottomTop", L"RightLeftBottomTop", L"TopBottomLeftRight",
			L"BottomTopLeftRight", L"TopBottomRightLeft", L"BottomTopRightLeft" };
		std::vector<TPropertyChoice> Choices;
		for (std::size_t I = 0; I < Labels.size(); ++I)
			Choices.emplace_back(static_cast<std::int64_t>(I), Labels[I]);
		auto Layout = TPanel::StaticClass().GetLayoutCapabilities();
		Layout.ManagesChildren = true;
		return TClassDescriptor(StaticIdentity(), &TPanel::StaticClass(),
			{ TPropertyDescriptor(
				  "FlowStyle", TValueKind::Integer,
				  [](const TComponent& O) -> TPropertyValue
				  {
					  return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetFlowStyle());
				  },
				  [](TComponent& O, const TPropertyValue& V)
				  {
					  Detail::DescriptorReceiver<C>(O).SetFlowStyle(static_cast<TFlowStyle>(std::get<std::int64_t>(V)));
				  },
				  nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				  [](TComponent& O)
				  {
					  (void)Detail::DescriptorReceiver<C>(O);
				  },
				  L"Direction of items and successive lines.", Choices, TReferenceLoadPhase::References, nullptr,
				  Detail::TPanelWrite<C, &C::FlowStyle_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, bool, &C::GetAutoWrap, &C::SetAutoWrap>("AutoWrap", nullptr, TPropertyRole::PersistentValue, nullptr,
					L"Start a new line when the current line fills.", {}, Detail::TPanelWrite<C, &C::AutoWrap_>::Prepare)
					.WithCategory(TPropertyCategory::Layout) },
			{}, TClassConstruction::Concrete, { { "FlowStyle", std::int64_t{ 0 } }, { "AutoWrap", true } }, {}, {}, nullptr, nullptr, nullptr, {},
			Layout);
	}();
	return Type;
}
