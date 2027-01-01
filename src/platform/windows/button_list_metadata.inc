namespace Detail
{
	template<int Low, int High>
	void ButtonListRange(const TPropertyValue& Value)
	{
		const auto N = std::get<std::int64_t>(Value);
		if (N < Low || N > High)
			throw std::out_of_range("Button list property is outside its supported range.");
	}

	template<class T>
	void ButtonListChildren(std::span<const TOwnedComponentValues> Children, const TComponentGraphView& Graph)
	{
		for (const auto& Child : Children)
			Graph.CheckRule(
				[&]
				{
					if (!Child.RequireClass("Items").IsA(T::StaticIdentity()))
						throw std::invalid_argument("Unexpected button collection member.");
				});
	}

	void ButtonItemOwner(const TClassDescriptor& Owner)
	{
		if (!Owner.IsA(TButtonGroup::StaticIdentity()) && !Owner.IsA(TButtonCategory::StaticIdentity()))
			throw std::invalid_argument("Button item needs a group or category.");
	}

	void ButtonCategoryOwner(const TClassDescriptor& Owner)
	{
		if (!Owner.IsA(TCategoryButtons::StaticIdentity()))
			throw std::invalid_argument("Button category needs a category buttons control.");
	}

	void ButtonItemChildren(std::span<const TOwnedComponentValues> C, const TComponentGraphView&)
	{
		if (!C.empty())
			throw std::invalid_argument("Button items cannot own children.");
	}
} // namespace Detail

const TClassIdentity& TButtonItem::StaticIdentity()
{
	static const TClassIdentity Id("TButtonItem", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TButtonItem::GetClassIdentity() const
{
	return StaticIdentity();
}

std::wstring_view TButtonItem::GetCaption() const
{
	GetContext().CheckThread();
	return Caption_;
}

void TButtonItem::SetCaption(std::wstring_view Value)
{
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	if (Caption_ == Value)
		return;
	Detail::TButtonListAccess::Set<TButtonItem, &TButtonItem::Caption_>(*this, std::wstring(Value));
}

int TButtonItem::GetImageIndex() const
{
	GetContext().CheckThread();
	return ImageIndex_;
}

void TButtonItem::SetImageIndex(int Value)
{
	CheckMutable();
	Detail::ButtonListRange<-1, 2147483647>(static_cast<std::int64_t>(Value));
	if (ImageIndex_ == Value)
		return;
	Detail::TButtonListAccess::Set<TButtonItem, &TButtonItem::ImageIndex_>(*this, Value);
}

TComponentRef<TAction> TButtonItem::GetAction() const
{
	GetContext().CheckThread();
	return Action_;
}

void TButtonItem::SetAction(TComponentRef<TAction> Value)
{
	CheckMutable();
	if (Action_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::TButtonListAccess::Set<TButtonItem, &TButtonItem::Action_>(*this, Value);
}

const TClassDescriptor& TButtonItem::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TButtonItem;
		constexpr auto P = TPropertyRole::PersistentValue;
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(),
			{ MakeProperty<C, std::wstring, &C::GetCaption, &C::SetCaption>(
				  "Caption", nullptr, P, nullptr, L"Caption", {}, Detail::TButtonListAccess::TWrite<C, &C::Caption_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, std::int64_t, &C::GetImageIndex, &C::SetImageIndex>("ImageIndex", nullptr, P, Detail::ButtonListRange<-1, 2147483647>,
					L"ImageIndex", {}, Detail::TButtonListAccess::TWrite<C, &C::ImageIndex_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				TPropertyDescriptor(
					"Action", TValueKind::ComponentReference,
					[](const TComponent& O) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetAction());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetAction(Detail::StoredReferenceValue<TAction>(V));
					},
					&TAction::StaticIdentity(), P, nullptr, nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"Action used by this button collection.", {}, TReferenceLoadPhase::Attachments, nullptr,
					Detail::TButtonListAccess::TWrite<C, &C::Action_>::Prepare, {}, TReferenceDeletion::Refuse)
					.WithCategory(TPropertyCategory::Action) },
			{}, TClassConstruction::Concrete,
			{ { "Caption", std::wstring{} }, { "ImageIndex", std::int64_t{ -1 } }, { "Action", TComponentRef<TComponent>{} } }, {}, {},
			Detail::ButtonItemOwner, Detail::ButtonItemChildren, Detail::ValidateLinkedControlGraph);
	}();
	return Type;
}

const TClassIdentity& TButtonCategory::StaticIdentity()
{
	static const TClassIdentity Id("TButtonCategory", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TButtonCategory::GetClassIdentity() const
{
	return StaticIdentity();
}

std::wstring_view TButtonCategory::GetCaption() const
{
	GetContext().CheckThread();
	return Caption_;
}

void TButtonCategory::SetCaption(std::wstring_view Value)
{
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	if (Caption_ == Value)
		return;
	Detail::TButtonListAccess::Set<TButtonCategory, &TButtonCategory::Caption_>(*this, std::wstring(Value));
}

bool TButtonCategory::GetCollapsed() const
{
	GetContext().CheckThread();
	return Collapsed_;
}

void TButtonCategory::SetCollapsed(bool Value)
{
	CheckMutable();
	if (Collapsed_ == Value)
		return;
	Detail::TButtonListAccess::Set<TButtonCategory, &TButtonCategory::Collapsed_>(*this, Value);
}

const TClassDescriptor& TButtonCategory::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TButtonCategory;
		constexpr auto P = TPropertyRole::PersistentValue;
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(),
			{ MakeProperty<C, std::wstring, &C::GetCaption, &C::SetCaption>(
				  "Caption", nullptr, P, nullptr, L"Caption", {}, Detail::TButtonListAccess::TWrite<C, &C::Caption_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, bool, &C::GetCollapsed, &C::SetCollapsed>(
					"Collapsed", nullptr, P, nullptr, L"Collapsed", {}, Detail::TButtonListAccess::TWrite<C, &C::Collapsed_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior) },
			{}, TClassConstruction::Concrete, { { "Caption", std::wstring{} }, { "Collapsed", false } }, {}, {}, Detail::ButtonCategoryOwner,
			Detail::ButtonListChildren<TButtonItem>, nullptr);
	}();
	return Type;
}

const TClassIdentity& TCustomButtonList::StaticIdentity()
{
	static const TClassIdentity Id("TCustomButtonList", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 100, 100 };

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCustomButtonList::GetClassIdentity() const
{
	return StaticIdentity();
}

int TCustomButtonList::GetButtonWidth() const
{
	GetContext().CheckThread();
	return Width_;
}

void TCustomButtonList::SetButtonWidth(int Value)
{
	CheckMutable();
	Detail::ButtonListRange<1, 32767>(static_cast<std::int64_t>(Value));
	if (Width_ == Value)
		return;
	Detail::TButtonListAccess::Set<TCustomButtonList, &TCustomButtonList::Width_>(*this, Value);
}

int TCustomButtonList::GetButtonHeight() const
{
	GetContext().CheckThread();
	return Height_;
}

void TCustomButtonList::SetButtonHeight(int Value)
{
	CheckMutable();
	Detail::ButtonListRange<1, 32767>(static_cast<std::int64_t>(Value));
	if (Height_ == Value)
		return;
	Detail::TButtonListAccess::Set<TCustomButtonList, &TCustomButtonList::Height_>(*this, Value);
}

int TCustomButtonList::GetBorderWidth() const
{
	GetContext().CheckThread();
	return Border_;
}

void TCustomButtonList::SetBorderWidth(int Value)
{
	CheckMutable();
	Detail::ButtonListRange<0, 32767>(static_cast<std::int64_t>(Value));
	if (Border_ == Value)
		return;
	Detail::TButtonListAccess::Set<TCustomButtonList, &TCustomButtonList::Border_>(*this, Value);
}

TComponentRef<TImageList> TCustomButtonList::GetImages() const
{
	GetContext().CheckThread();
	return Images_;
}

void TCustomButtonList::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Images_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::TButtonListAccess::Set<TCustomButtonList, &TCustomButtonList::Images_>(*this, Value);
}

const TClassDescriptor& TCustomButtonList::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCustomButtonList;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto Props = Detail::WithLayoutProperties<63>(
            std::array{MakeProperty<C, std::int64_t, &C::GetButtonWidth, &C::SetButtonWidth>(
                           "ButtonWidth", nullptr, P, Detail::ButtonListRange<1, 32767>, L"ButtonWidth", {},
                           Detail::TButtonListAccess::TWrite<C, &C::Width_>::Prepare).WithCategory(TPropertyCategory::Layout),
                       MakeProperty<C, std::int64_t, &C::GetButtonHeight, &C::SetButtonHeight>(
                           "ButtonHeight", nullptr, P, Detail::ButtonListRange<1, 32767>, L"ButtonHeight", {},
                           Detail::TButtonListAccess::TWrite<C, &C::Height_>::Prepare).WithCategory(TPropertyCategory::Layout),
                       MakeProperty<C, std::int64_t, &C::GetBorderWidth, &C::SetBorderWidth>(
                           "BorderWidth", nullptr, P, Detail::ButtonListRange<0, 32767>, L"BorderWidth", {},
                           Detail::TButtonListAccess::TWrite<C, &C::Border_>::Prepare).WithCategory(TPropertyCategory::Appearance),
                       TPropertyDescriptor(
                           "Images", TValueKind::ComponentReference,
                           [](const TComponent& O) -> TPropertyValue {
                               return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetImages());
                           },
                           [](TComponent& O, const TPropertyValue& V) {
                               Detail::DescriptorReceiver<C>(O).SetImages(Detail::StoredReferenceValue<TImageList>(V));
                           },
                           &TImageList::StaticIdentity(), P, nullptr, nullptr,
                           [](TComponent& O) { (void)Detail::DescriptorReceiver<C>(O); },
                           L"Images used by this button collection.", {}, TReferenceLoadPhase::References, nullptr,
                           Detail::TButtonListAccess::TWrite<C, &C::Images_>::Prepare, {}, TReferenceDeletion::Clear).WithCategory(TPropertyCategory::Appearance)});
		const auto Defaults = Detail::WithLayoutDefaults<63>(std::array<TPropertyAssignment, 6>{ { { "TabStop", true },
			{ "ButtonWidth", std::int64_t{ 24 } }, { "ButtonHeight", std::int64_t{ 24 } }, { "BorderWidth", std::int64_t{ 0 } },
			{ "Images", TComponentRef<TComponent>{} }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 100, 100 } } } } });
		auto Colors = Detail::ParentBackgroundMetadata(TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText });
		for (const auto& Property : Props)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Colors.Properties), {}, TClassConstruction::Abstract,
			std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr,
			std::array<std::string_view, 1>{ "Caption" }, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TButtonGroup::StaticIdentity()
{
	static const TClassIdentity Id("TButtonGroup", &TCustomButtonList::StaticIdentity(),
		[]
		{
			auto Traits = TCustomButtonList::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TButtonGroup::GetClassIdentity() const
{
	return StaticIdentity();
}

unsigned TButtonGroup::GetOptions() const
{
	GetContext().CheckThread();
	return Options_;
}

void TButtonGroup::SetOptions(unsigned Value)
{
	CheckMutable();
	Detail::ButtonListRange<0, 15>(static_cast<std::int64_t>(Value));
	if (Options_ == Value)
		return;
	Detail::TButtonListAccess::Set<TButtonGroup, &TButtonGroup::Options_>(*this, Value);
}

const TClassDescriptor& TButtonGroup::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TButtonGroup;
		constexpr auto P = TPropertyRole::PersistentValue;
		return TClassDescriptor(StaticIdentity(), &TCustomButtonList::StaticClass(),
			{ MakeProperty<C, std::int64_t, &C::GetOptions, &C::SetOptions>("Options", nullptr, P, Detail::ButtonListRange<0, 15>,
				L"Reorder 1, full size 2, group selection 4, show captions 8.", {}, Detail::TButtonListAccess::TWrite<C, &C::Options_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior)
					.WithSetMembers({ "AllowReorder", "FullSize", "GroupStyle", "ShowCaptions" }) },
			{ MakeEvent<C, &C::GetOnButtonClicked>("OnButtonClicked", L"After an unbound button is activated, with its index in Items.")
					.WithCategory(TPropertyCategory::Action),
				MakeEvent<C, &C::GetOnHotButton>("OnHotButton", L"When the hot button changes, with its index or -1 for none.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnReorderButton>("OnReorderButton", L"After a button moves, with its previous and new indices.")
					.WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, { { "Options", std::int64_t{ 8 } } }, {}, {}, nullptr, Detail::ButtonListChildren<TButtonItem>, nullptr);
	}();
	return Type;
}

const TClassIdentity& TCategoryButtons::StaticIdentity()
{
	static const TClassIdentity Id("TCategoryButtons", &TCustomButtonList::StaticIdentity(),
		[]
		{
			auto Traits = TCustomButtonList::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCategoryButtons::GetClassIdentity() const
{
	return StaticIdentity();
}

unsigned TCategoryButtons::GetButtonOptions() const
{
	GetContext().CheckThread();
	return Options_;
}

void TCategoryButtons::SetButtonOptions(unsigned Value)
{
	CheckMutable();
	Detail::ButtonListRange<0, 511>(static_cast<std::int64_t>(Value));
	if (Options_ == Value)
		return;
	Detail::TButtonListAccess::Set<TCategoryButtons, &TCategoryButtons::Options_>(*this, Value);
}

TButtonFlow TCategoryButtons::GetButtonFlow() const
{
	GetContext().CheckThread();
	return Flow_;
}

void TCategoryButtons::SetButtonFlow(TButtonFlow Value)
{
	CheckMutable();
	Detail::ButtonListRange<0, 1>(static_cast<std::int64_t>(Value));
	if (Flow_ == Value)
		return;
	Detail::TButtonListAccess::Set<TCategoryButtons, &TCategoryButtons::Flow_>(*this, Value);
}

const TClassDescriptor& TCategoryButtons::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCategoryButtons;
		constexpr auto P = TPropertyRole::PersistentValue;
		return TClassDescriptor(StaticIdentity(), &TCustomButtonList::StaticClass(),
			{ MakeProperty<C, std::int64_t, &C::GetButtonOptions, &C::SetButtonOptions>("ButtonOptions", nullptr, P, Detail::ButtonListRange<0, 511>,
				  L"Reorder 1, copy 2, full size 4, gradient 8, captions 16, vertical headers 32, bold headers 64, "
				  L"plus/minus 128, header border 256.",
				  {}, Detail::TButtonListAccess::TWrite<C, &C::Options_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior)
					.WithSetMembers({ "AllowReorder", "AllowCopyingButtons", "FullSize", "GradientFill", "ShowCaptions", "VerticalCategoryCaptions",
						"BoldCaptions", "UsePlusMinus", "CaptionOnlyBorder" }),
				TPropertyDescriptor(
					"ButtonFlow", TValueKind::Integer,
					[](const TComponent& O) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetButtonFlow());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetButtonFlow(static_cast<TButtonFlow>(std::get<std::int64_t>(V)));
					},
					nullptr, P, Detail::ButtonListRange<0, 1>, nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"Direction in which the categories are arranged.",
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Vertical" }, TPropertyChoice{ std::int64_t{ 1 }, L"Horizontal" } },
					TReferenceLoadPhase::References, nullptr, Detail::TButtonListAccess::TWrite<C, &C::Flow_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior) },
			{ MakeEvent<C, &C::GetOnButtonClicked>("OnButtonClicked", L"After an unbound category button is activated.")
					.WithCategory(TPropertyCategory::Action),
				MakeEvent<C, &C::GetOnCategoryClicked>("OnCategoryClicked", L"When a category header is activated.")
					.WithCategory(TPropertyCategory::Action),
				MakeEvent<C, &C::GetOnHotButton>("OnHotButton", L"When the hot button changes, including leaving a button.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnReorderButton>("OnReorderButton", L"After a button moves, with the button and its previous and new categories.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnReorderCategory>(
					"OnReorderCategory", L"After a category moves, with the moved category and the category at the destination before the move.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnCategoryCollapse>("OnCategoryCollapse", L"When a category opens or closes, with its new collapsed state.")
					.WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, { { "ButtonOptions", std::int64_t{ 56 } }, { "ButtonFlow", std::int64_t{ 0 } } }, {}, {}, nullptr,
			Detail::ButtonListChildren<TButtonCategory>, nullptr);
	}();
	return Type;
}
