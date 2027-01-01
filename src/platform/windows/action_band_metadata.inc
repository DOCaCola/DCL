namespace Detail
{
	void CheckActionKeyTip(std::wstring_view Value)
	{
		if (Value.size() > 3 ||
			std::ranges::any_of(Value,
				[](wchar_t C)
				{
					return !iswalnum(C);
				}))
			throw std::invalid_argument("A ribbon KeyTip may contain up to three letters or digits.");
	}

	void ValidateActionKeyTip(const TPropertyValue& V)
	{
		CheckActionKeyTip(std::get<std::wstring>(V));
	}

}

const TClassIdentity& TActionManager::StaticIdentity()
{
	static const TClassIdentity Id("TActionManager", &TActionList::StaticIdentity());
	return Id;
}

const TClassIdentity& TActionManager::GetClassIdentity() const
{
	return StaticIdentity();
}

TComponentRef<TActionList> TActionManager::GetActionList() const
{
	GetContext().CheckThread();
	return ActionList_;
}

void TActionManager::SetActionList(TComponentRef<TActionList> Value)
{
	Detail::TActionBandAccess::Set<TActionManager, &TActionManager::ActionList_>(*this, Value);
}

TComponentRef<TActionBarColorMap> TActionManager::GetColorMap() const
{
	GetContext().CheckThread();
	return ColorMap_;
}

void TActionManager::SetColorMap(TComponentRef<TActionBarColorMap> Value)
{
	Detail::TActionBandAccess::Set<TActionManager, &TActionManager::ColorMap_>(*this, Value);
}

const TClassDescriptor& TActionManager::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TActionManager;
		return TClassDescriptor(StaticIdentity(), &TActionList::StaticClass(),
			{ MakeProperty<C, TStringList, &C::GetPrioritySchedule, &C::SetPrioritySchedule>(
				  "PrioritySchedule", nullptr, TPropertyRole::PersistentValue,
				  [](const TPropertyValue& V)
				  {
					  Detail::ValidateSchedule(std::get<TStringList>(V));
				  },
				  L"Sessions a menu item stays visible for each use count (uses=sessions). Empty shows all items.", {},
				  Detail::TActionBandAccess::TWrite<C, &C::Schedule_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
				MakeProperty<C, std::wstring, &C::GetFileName, &C::SetFileName>("FileName", nullptr, TPropertyRole::PersistentValue, nullptr,
					L"External action customization file.", {}, Detail::TActionBandAccess::TWrite<C, &C::FileName_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior),
				TPropertyDescriptor(
					"ActionList", TValueKind::ComponentReference,
					[](const TComponent& O) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetActionList());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetActionList(Detail::StoredReferenceValue<TActionList>(V));
					},
					&TActionList::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"ActionList", {}, TReferenceLoadPhase::Attachments, nullptr, Detail::TActionBandAccess::TWrite<C, &C::ActionList_>::Prepare)
					.WithCategory(TPropertyCategory::Action),
				TPropertyDescriptor(
					"ColorMap", TValueKind::ComponentReference,
					[](const TComponent& O) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetColorMap());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetColorMap(Detail::StoredReferenceValue<TActionBarColorMap>(V));
					},
					&TActionBarColorMap::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"ColorMap", {}, TReferenceLoadPhase::Attachments, nullptr, Detail::TActionBandAccess::TWrite<C, &C::ColorMap_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance) },
			{}, TClassConstruction::Concrete,
			{ { "PrioritySchedule", Detail::DefaultPrioritySchedule() }, { "FileName", std::wstring{} },
				{ "ActionList", TComponentRef<TComponent>{} }, { "ColorMap", TComponentRef<TComponent>{} } },
			{}, {}, nullptr, nullptr, Detail::ValidateActionManager);
	}();
	return Type;
}

const TClassIdentity& TActionClients::StaticIdentity()
{
	static const TClassIdentity Id("TActionClients", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Abstract;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TActionClients::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TActionClients::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TActionClients;
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), {}, {}, TClassConstruction::Abstract, {}, {}, {}, nullptr,
			Detail::ButtonListChildren<TActionClientItem>, nullptr);
	}();
	return Type;
}

const TClassIdentity& TActionClientItem::StaticIdentity()
{
	static const TClassIdentity Id("TActionClientItem", &TActionClients::StaticIdentity(),
		[]
		{
			auto Traits = TActionClients::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.PublishesVisible = true;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TActionClientItem::GetClassIdentity() const
{
	return StaticIdentity();
}

std::wstring_view TActionClientItem::GetCaption() const
{
	GetContext().CheckThread();
	return Caption_;
}

void TActionClientItem::SetCaption(std::wstring_view Value)
{
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::Caption_>(*this, std::wstring(Value));
}

TComponentRef<TWinControl> TActionClientItem::GetControl() const
{
	GetContext().CheckThread();
	return Control_;
}

void TActionClientItem::SetControl(TComponentRef<TWinControl> Value)
{
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::Control_>(*this, Value);
}

std::wstring_view TActionClientItem::GetKeyTip() const
{
	GetContext().CheckThread();
	return KeyTip_;
}

void TActionClientItem::SetKeyTip(std::wstring_view Value)
{
	Detail::CheckActionKeyTip(Value);
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::KeyTip_>(*this, std::wstring(Value));
}

TComponentRef<TAction> TActionClientItem::GetAction() const
{
	GetContext().CheckThread();
	return Action_;
}

void TActionClientItem::SetAction(TComponentRef<TAction> Value)
{
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::Action_>(*this, Value);
}

std::int64_t TActionClientItem::GetGroupIndex() const
{
	GetContext().CheckThread();
	return GroupIndex_;
}

void TActionClientItem::SetGroupIndex(std::int64_t Value)
{
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::GroupIndex_>(*this, Value);
}

TComponentRef<TActionClientItem> TActionMainMenuBar::GetWindowMenu() const
{
	GetContext().CheckThread();
	return WindowMenu_;
}

void TActionMainMenuBar::SetWindowMenu(TComponentRef<TActionClientItem> Value)
{
	Detail::TActionBandAccess::Set<TActionMainMenuBar, &TActionMainMenuBar::WindowMenu_>(*this, Value);
}

int TActionClientItem::GetImageIndex() const
{
	GetContext().CheckThread();
	return ImageIndex_;
}

void TActionClientItem::SetImageIndex(int Value)
{
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::ImageIndex_>(*this, Value);
}

bool TActionClientItem::GetShowGlyph() const
{
	GetContext().CheckThread();
	return ShowGlyph_;
}

void TActionClientItem::SetShowGlyph(bool Value)
{
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::ShowGlyph_>(*this, Value);
}

bool TActionClientItem::GetShowCaption() const
{
	GetContext().CheckThread();
	return ShowCaption_;
}

void TActionClientItem::SetShowCaption(bool Value)
{
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::ShowCaption_>(*this, Value);
}

bool TActionClientItem::GetVisible() const
{
	GetContext().CheckThread();
	return Visible_;
}

void TActionClientItem::SetVisible(bool Value)
{
	Detail::TActionBandAccess::Set<TActionClientItem, &TActionClientItem::Visible_>(*this, Value);
}

const TClassDescriptor& TActionClientItem::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TActionClientItem;
		return TClassDescriptor(
			StaticIdentity(), &TActionClients::StaticClass(),
			{ TPropertyDescriptor(
				  "Control", TValueKind::ComponentReference,
				  [](const TComponent& O) -> TPropertyValue
				  {
					  return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetControl());
				  },
				  [](TComponent& O, const TPropertyValue& V)
				  {
					  Detail::DescriptorReceiver<C>(O).SetControl(Detail::StoredReferenceValue<TWinControl>(V));
				  },
				  &TWinControl::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
				  [](TComponent& O)
				  {
					  (void)Detail::DescriptorReceiver<C>(O);
				  },
				  L"Editor hosted by this action client.", {}, TReferenceLoadPhase::Attachments, nullptr,
				  Detail::TActionBandAccess::TWrite<C, &C::Control_>::Prepare, {}, TReferenceDeletion::Clear)
					.WithCategory(TPropertyCategory::Layout),
				MakeProperty<C, std::wstring, &C::GetKeyTip, &C::SetKeyTip>("KeyTip", nullptr, TPropertyRole::PersistentValue,
					Detail::ValidateActionKeyTip, L"Keyboard sequence shown in ribbon mode.", {},
					Detail::TActionBandAccess::TWrite<C, &C::KeyTip_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::wstring, &C::GetCaption, &C::SetCaption>("Caption", nullptr, TPropertyRole::PersistentValue, nullptr, L"Caption",
					{}, Detail::TActionBandAccess::TWrite<C, &C::Caption_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithTextLines(TTextLines::Single),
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
					&TAction::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"Action", {}, TReferenceLoadPhase::Attachments, nullptr, Detail::TActionBandAccess::TWrite<C, &C::Action_>::Prepare)
					.WithCategory(TPropertyCategory::Action),
				MakeProperty<C, std::int64_t, &C::GetGroupIndex, &C::SetGroupIndex>("GroupIndex", nullptr, TPropertyRole::PersistentValue, nullptr,
					L"Heading group for document menu merging.", {}, Detail::TActionBandAccess::TWrite<C, &C::GroupIndex_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetImageIndex, &C::SetImageIndex>("ImageIndex", nullptr, TPropertyRole::PersistentValue, nullptr,
					L"ImageIndex", {}, Detail::TActionBandAccess::TWrite<C, &C::ImageIndex_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageIndex)),
				MakeProperty<C, bool, &C::GetShowGlyph, &C::SetShowGlyph>("ShowGlyph", nullptr, TPropertyRole::PersistentValue, nullptr,
					L"Display the item image.", {}, Detail::TActionBandAccess::TWrite<C, &C::ShowGlyph_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, bool, &C::GetShowCaption, &C::SetShowCaption>("ShowCaption", nullptr, TPropertyRole::PersistentValue, nullptr,
					L"ShowCaption", {}, Detail::TActionBandAccess::TWrite<C, &C::ShowCaption_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, bool, &C::GetVisible, &C::SetVisible>("Visible", nullptr, TPropertyRole::PersistentValue, nullptr, L"Visible", {},
					Detail::TActionBandAccess::TWrite<C, &C::Visible_>::Prepare)
					.WithCategory(TPropertyCategory::Behavior) },
			{}, TClassConstruction::Concrete,
			{ { "Control", TComponentRef<TComponent>{} }, { "KeyTip", std::wstring{} }, { "Caption", std::wstring{} },
				{ "Action", TComponentRef<TComponent>{} }, { "GroupIndex", std::int64_t{ 0 } }, { "ImageIndex", std::int64_t{ -1 } },
				{ "ShowGlyph", true }, { "ShowCaption", true }, { "Visible", true } },
			{}, {},
			[](const TClassDescriptor& Owner)
			{
				if (!Owner.IsA(TActionClients::StaticIdentity()))
					throw std::invalid_argument("Action client requires an ActionBars entry or another client.");
			},
			nullptr, Detail::ValidateActionClient);
	}();
	return Type;
}

const TClassIdentity& TActionBarItem::StaticIdentity()
{
	static const TClassIdentity Id("TActionBarItem", &TActionClients::StaticIdentity(),
		[]
		{
			auto Traits = TActionClients::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TActionBarItem::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TActionBarItem::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TActionBarItem;
		return TClassDescriptor(
			StaticIdentity(), &TActionClients::StaticClass(), {}, {}, TClassConstruction::Concrete, {}, {}, {},
			[](const TClassDescriptor& Owner)
			{
				if (!Owner.IsA(TActionManager::StaticIdentity()))
					throw std::invalid_argument("ActionBars entries require an Action Manager.");
			},
			nullptr, nullptr);
	}();
	return Type;
}

const TClassIdentity& TActionBarColorMap::StaticIdentity()
{
	static const TClassIdentity Id("TActionBarColorMap", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Abstract;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TActionBarColorMap::GetClassIdentity() const
{
	return StaticIdentity();
}

TColorValue TActionBarColorMap::GetColor() const
{
	GetContext().CheckThread();
	return Color_;
}

void TActionBarColorMap::SetColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::Color_>(*this, Value);
}

TColorValue TActionBarColorMap::GetFontColor() const
{
	GetContext().CheckThread();
	return FontColor_;
}

void TActionBarColorMap::SetFontColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::FontColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetMenuColor() const
{
	GetContext().CheckThread();
	return MenuColor_;
}

void TActionBarColorMap::SetMenuColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::MenuColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetSelectedColor() const
{
	GetContext().CheckThread();
	return SelectedColor_;
}

void TActionBarColorMap::SetSelectedColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::SelectedColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetSelectedFontColor() const
{
	GetContext().CheckThread();
	return SelectedFontColor_;
}

void TActionBarColorMap::SetSelectedFontColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::SelectedFontColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetDisabledFontColor() const
{
	GetContext().CheckThread();
	return DisabledFontColor_;
}

void TActionBarColorMap::SetDisabledFontColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::DisabledFontColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetBtnFrameColor() const
{
	GetContext().CheckThread();
	return BtnFrameColor_;
}

void TActionBarColorMap::SetBtnFrameColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::BtnFrameColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetHotColor() const
{
	GetContext().CheckThread();
	return HotColor_;
}

void TActionBarColorMap::SetHotColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::HotColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetMenuBorderColor() const
{
	GetContext().CheckThread();
	return MenuBorderColor_;
}

void TActionBarColorMap::SetMenuBorderColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::MenuBorderColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetSeparatorColor() const
{
	GetContext().CheckThread();
	return SeparatorColor_;
}

void TActionBarColorMap::SetSeparatorColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::SeparatorColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetGutterColor() const
{
	GetContext().CheckThread();
	return GutterColor_;
}

void TActionBarColorMap::SetGutterColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::GutterColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetGlyphColor() const
{
	GetContext().CheckThread();
	return GlyphColor_;
}

void TActionBarColorMap::SetGlyphColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::GlyphColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetSelectedGlyphColor() const
{
	GetContext().CheckThread();
	return SelectedGlyphColor_;
}

void TActionBarColorMap::SetSelectedGlyphColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::SelectedGlyphColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetCheckedColor() const
{
	GetContext().CheckThread();
	return CheckedColor_;
}

void TActionBarColorMap::SetCheckedColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::CheckedColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetCheckedFrameColor() const
{
	GetContext().CheckThread();
	return CheckedFrameColor_;
}

void TActionBarColorMap::SetCheckedFrameColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::CheckedFrameColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetCheckMarkColor() const
{
	GetContext().CheckThread();
	return CheckMarkColor_;
}

void TActionBarColorMap::SetCheckMarkColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::CheckMarkColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetSelectedCheckMarkColor() const
{
	GetContext().CheckThread();
	return SelectedCheckMarkColor_;
}

void TActionBarColorMap::SetSelectedCheckMarkColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::SelectedCheckMarkColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetSelectedCheckedColor() const
{
	GetContext().CheckThread();
	return SelectedCheckedColor_;
}

void TActionBarColorMap::SetSelectedCheckedColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::SelectedCheckedColor_>(*this, Value);
}

TColorValue TActionBarColorMap::GetSeparatorAccentColor() const
{
	GetContext().CheckThread();
	return SeparatorAccentColor_;
}

void TActionBarColorMap::SetSeparatorAccentColor(TColorValue Value)
{
	Detail::TActionBandAccess::Set<TActionBarColorMap, &TActionBarColorMap::SeparatorAccentColor_>(*this, Value);
}

TActionBarColorMap::TActionBarColorMap(TConstructionKey K)
	: TComponent(K)
{
	Color_ = TSystemColor::ControlFace;
	FontColor_ = TSystemColor::WindowText;
	MenuColor_ = TSystemColor::ControlFace;
	SelectedColor_ = TSystemColor::Highlight;
	SelectedFontColor_ = TSystemColor::HighlightText;
	DisabledFontColor_ = TSystemColor::GrayText;
	BtnFrameColor_ = TSystemColor::Shadow;
	HotColor_ = TSystemColor::Highlight;
	MenuBorderColor_ = TSystemColor::Shadow;
	SeparatorColor_ = TSystemColor::Shadow;
	GutterColor_ = TSystemColor::ControlFace;
	GlyphColor_ = TSystemColor::WindowText;
	SelectedGlyphColor_ = TSystemColor::HighlightText;
	CheckedColor_ = TSystemColor::ControlFace;
	CheckedFrameColor_ = TSystemColor::Shadow;
	CheckMarkColor_ = TSystemColor::WindowText;
	SelectedCheckMarkColor_ = TSystemColor::WindowText;
	SelectedCheckedColor_ = TSystemColor::ControlFace;
	SeparatorAccentColor_ = TSystemColor::Light;
}

const TClassDescriptor& TActionBarColorMap::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TActionBarColorMap;
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(),
			{ MakeProperty<C, TColorValue, &C::GetColor, &C::SetColor>("Color", nullptr, TPropertyRole::PersistentValue,
				  Detail::TActionBandAccess::ValidateColorProperty, L"Color", {}, Detail::TActionBandAccess::TWrite<C, &C::Color_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetFontColor, &C::SetFontColor>("FontColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"FontColor", {}, Detail::TActionBandAccess::TWrite<C, &C::FontColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetMenuColor, &C::SetMenuColor>("MenuColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"MenuColor", {}, Detail::TActionBandAccess::TWrite<C, &C::MenuColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetSelectedColor, &C::SetSelectedColor>("SelectedColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"SelectedColor", {},
					Detail::TActionBandAccess::TWrite<C, &C::SelectedColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetSelectedFontColor, &C::SetSelectedFontColor>("SelectedFontColor", nullptr,
					TPropertyRole::PersistentValue, Detail::TActionBandAccess::ValidateColorProperty, L"SelectedFontColor", {},
					Detail::TActionBandAccess::TWrite<C, &C::SelectedFontColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetDisabledFontColor, &C::SetDisabledFontColor>("DisabledFontColor", nullptr,
					TPropertyRole::PersistentValue, Detail::TActionBandAccess::ValidateColorProperty, L"DisabledFontColor", {},
					Detail::TActionBandAccess::TWrite<C, &C::DisabledFontColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetBtnFrameColor, &C::SetBtnFrameColor>("BtnFrameColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"BtnFrameColor", {},
					Detail::TActionBandAccess::TWrite<C, &C::BtnFrameColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetHotColor, &C::SetHotColor>("HotColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"Face of a bar item under the pointer.", {},
					Detail::TActionBandAccess::TWrite<C, &C::HotColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetMenuBorderColor, &C::SetMenuBorderColor>("MenuBorderColor", nullptr,
					TPropertyRole::PersistentValue, Detail::TActionBandAccess::ValidateColorProperty,
					L"Frame of a dropdown and of the open heading joined to it.", {},
					Detail::TActionBandAccess::TWrite<C, &C::MenuBorderColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetSeparatorColor, &C::SetSeparatorColor>("SeparatorColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"Separator lines between items.", {},
					Detail::TActionBandAccess::TWrite<C, &C::SeparatorColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetGutterColor, &C::SetGutterColor>("GutterColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"Icon column of a dropdown.", {},
					Detail::TActionBandAccess::TWrite<C, &C::GutterColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetGlyphColor, &C::SetGlyphColor>("GlyphColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"Submenu arrows.", {},
					Detail::TActionBandAccess::TWrite<C, &C::GlyphColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetSelectedGlyphColor, &C::SetSelectedGlyphColor>("SelectedGlyphColor", nullptr,
					TPropertyRole::PersistentValue, Detail::TActionBandAccess::ValidateColorProperty, L"Submenu arrow of the item under the pointer.",
					{}, Detail::TActionBandAccess::TWrite<C, &C::SelectedGlyphColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetCheckedColor, &C::SetCheckedColor>("CheckedColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"Box behind the check mark of a checked item.", {},
					Detail::TActionBandAccess::TWrite<C, &C::CheckedColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetCheckedFrameColor, &C::SetCheckedFrameColor>("CheckedFrameColor", nullptr,
					TPropertyRole::PersistentValue, Detail::TActionBandAccess::ValidateColorProperty, L"Frame of the box behind a check mark.", {},
					Detail::TActionBandAccess::TWrite<C, &C::CheckedFrameColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetCheckMarkColor, &C::SetCheckMarkColor>("CheckMarkColor", nullptr, TPropertyRole::PersistentValue,
					Detail::TActionBandAccess::ValidateColorProperty, L"Check mark of a checked item.", {},
					Detail::TActionBandAccess::TWrite<C, &C::CheckMarkColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetSelectedCheckMarkColor, &C::SetSelectedCheckMarkColor>("SelectedCheckMarkColor", nullptr,
					TPropertyRole::PersistentValue, Detail::TActionBandAccess::ValidateColorProperty,
					L"Check mark of the checked item under the pointer.", {},
					Detail::TActionBandAccess::TWrite<C, &C::SelectedCheckMarkColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetSelectedCheckedColor, &C::SetSelectedCheckedColor>("SelectedCheckedColor", nullptr,
					TPropertyRole::PersistentValue, Detail::TActionBandAccess::ValidateColorProperty,
					L"Box behind the check mark of the checked item under the pointer.", {},
					Detail::TActionBandAccess::TWrite<C, &C::SelectedCheckedColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)),
				MakeProperty<C, TColorValue, &C::GetSeparatorAccentColor, &C::SetSeparatorAccentColor>("SeparatorAccentColor", nullptr,
					TPropertyRole::PersistentValue, Detail::TActionBandAccess::ValidateColorProperty, L"Light line beside each separator line.", {},
					Detail::TActionBandAccess::TWrite<C, &C::SeparatorAccentColor_>::Prepare)
					.WithCategory(TPropertyCategory::Appearance)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color)) },
			{}, TClassConstruction::Abstract,
			{ { "Color", TColorValue{ TSystemColor::ControlFace } }, { "FontColor", TColorValue{ TSystemColor::WindowText } },
				{ "MenuColor", TColorValue{ TSystemColor::ControlFace } }, { "SelectedColor", TColorValue{ TSystemColor::Highlight } },
				{ "SelectedFontColor", TColorValue{ TSystemColor::HighlightText } }, { "DisabledFontColor", TColorValue{ TSystemColor::GrayText } },
				{ "BtnFrameColor", TColorValue{ TSystemColor::Shadow } }, { "HotColor", TColorValue{ TSystemColor::Highlight } },
				{ "MenuBorderColor", TColorValue{ TSystemColor::Shadow } }, { "SeparatorColor", TColorValue{ TSystemColor::Shadow } },
				{ "GutterColor", TColorValue{ TSystemColor::ControlFace } }, { "GlyphColor", TColorValue{ TSystemColor::WindowText } },
				{ "SelectedGlyphColor", TColorValue{ TSystemColor::HighlightText } }, { "CheckedColor", TColorValue{ TSystemColor::ControlFace } },
				{ "CheckedFrameColor", TColorValue{ TSystemColor::Shadow } }, { "CheckMarkColor", TColorValue{ TSystemColor::WindowText } },
				{ "SelectedCheckMarkColor", TColorValue{ TSystemColor::WindowText } },
				{ "SelectedCheckedColor", TColorValue{ TSystemColor::ControlFace } },
				{ "SeparatorAccentColor", TColorValue{ TSystemColor::Light } } },
			{}, {}, nullptr, nullptr, nullptr);
	}();
	return Type;
}

const TClassIdentity& TStandardColorMap::StaticIdentity()
{
	static const TClassIdentity Id("TStandardColorMap", &TActionBarColorMap::StaticIdentity(),
		[]
		{
			auto Traits = TActionBarColorMap::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TStandardColorMap::GetClassIdentity() const
{
	return StaticIdentity();
}

TStandardColorMap::TStandardColorMap(TConstructionKey K)
	: TActionBarColorMap(K)
{
}

const TClassDescriptor& TStandardColorMap::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TStandardColorMap;
		return TClassDescriptor(
			StaticIdentity(), &TActionBarColorMap::StaticClass(), {}, {}, TClassConstruction::Concrete, {}, {}, {}, nullptr, nullptr, nullptr);
	}();
	return Type;
}

const TClassIdentity& TXPColorMap::StaticIdentity()
{
	static const TClassIdentity Id("TXPColorMap", &TActionBarColorMap::StaticIdentity(),
		[]
		{
			auto Traits = TActionBarColorMap::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TXPColorMap::GetClassIdentity() const
{
	return StaticIdentity();
}

TXPColorMap::TXPColorMap(TConstructionKey K)
	: TActionBarColorMap(K)
{
	SetColor(TSystemColor::ControlFace);
	SetFontColor(TSystemColor::WindowText);
	SetMenuColor(TSystemColor::Window);
	SetSelectedColor(TRgbColor{ 193, 210, 238 });
	SetSelectedFontColor(TRgbColor{ 0, 0, 0 });
	SetDisabledFontColor(TSystemColor::GrayText);
	SetBtnFrameColor(TRgbColor{ 49, 106, 197 });
	SetHotColor(TRgbColor{ 193, 210, 238 });
	SetSeparatorColor(TSystemColor::GrayText);
	SetSelectedGlyphColor(TRgbColor{ 0, 0, 0 });
	SetCheckedColor(TRgbColor{ 193, 210, 238 });
	SetCheckedFrameColor(TRgbColor{ 49, 106, 197 });
	SetSelectedCheckMarkColor(TRgbColor{ 0, 0, 0 });
	SetSelectedCheckedColor(TRgbColor{ 193, 210, 238 });
	SetSeparatorAccentColor(TSystemColor::Window);
}

const TClassDescriptor& TXPColorMap::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TXPColorMap;
		return TClassDescriptor(StaticIdentity(), &TActionBarColorMap::StaticClass(), {}, {}, TClassConstruction::Concrete,
			{ { "Color", TColorValue{ TSystemColor::ControlFace } }, { "FontColor", TColorValue{ TSystemColor::WindowText } },
				{ "MenuColor", TColorValue{ TSystemColor::Window } }, { "SelectedColor", TColorValue{ TRgbColor{ 193, 210, 238 } } },
				{ "SelectedFontColor", TColorValue{ TRgbColor{ 0, 0, 0 } } }, { "DisabledFontColor", TColorValue{ TSystemColor::GrayText } },
				{ "BtnFrameColor", TColorValue{ TRgbColor{ 49, 106, 197 } } }, { "HotColor", TColorValue{ TRgbColor{ 193, 210, 238 } } },
				{ "SeparatorColor", TColorValue{ TSystemColor::GrayText } }, { "SelectedGlyphColor", TColorValue{ TRgbColor{ 0, 0, 0 } } },
				{ "CheckedColor", TColorValue{ TRgbColor{ 193, 210, 238 } } }, { "CheckedFrameColor", TColorValue{ TRgbColor{ 49, 106, 197 } } },
				{ "SelectedCheckMarkColor", TColorValue{ TRgbColor{ 0, 0, 0 } } },
				{ "SelectedCheckedColor", TColorValue{ TRgbColor{ 193, 210, 238 } } },
				{ "SeparatorAccentColor", TColorValue{ TSystemColor::Window } } },
			{}, {}, nullptr, nullptr, nullptr);
	}();
	return Type;
}

const TClassIdentity& TTwilightColorMap::StaticIdentity()
{
	static const TClassIdentity Id("TTwilightColorMap", &TActionBarColorMap::StaticIdentity(),
		[]
		{
			auto Traits = TActionBarColorMap::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TTwilightColorMap::GetClassIdentity() const
{
	return StaticIdentity();
}

TTwilightColorMap::TTwilightColorMap(TConstructionKey K)
	: TActionBarColorMap(K)
{
	SetColor(TRgbColor{ 0, 0, 0 });
	SetFontColor(TRgbColor{ 255, 255, 255 });
	SetMenuColor(TRgbColor{ 0, 0, 0 });
	SetSelectedColor(TRgbColor{ 64, 64, 64 });
	SetSelectedFontColor(TRgbColor{ 255, 255, 255 });
	SetDisabledFontColor(TSystemColor::GrayText);
	SetBtnFrameColor(TRgbColor{ 96, 96, 96 });
	SetHotColor(TRgbColor{ 64, 64, 64 });
	SetMenuBorderColor(TRgbColor{ 96, 96, 96 });
	SetSeparatorColor(TRgbColor{ 96, 96, 96 });
	SetGutterColor(TRgbColor{ 0, 0, 0 });
	SetGlyphColor(TRgbColor{ 255, 255, 255 });
	SetSelectedGlyphColor(TRgbColor{ 255, 255, 255 });
	SetCheckedColor(TRgbColor{ 64, 64, 64 });
	SetCheckedFrameColor(TRgbColor{ 96, 96, 96 });
	SetCheckMarkColor(TRgbColor{ 255, 255, 255 });
	SetSelectedCheckMarkColor(TRgbColor{ 255, 255, 255 });
	SetSelectedCheckedColor(TRgbColor{ 64, 64, 64 });
	SetSeparatorAccentColor(TRgbColor{ 0, 0, 0 });
}

const TClassDescriptor& TTwilightColorMap::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TTwilightColorMap;
		return TClassDescriptor(StaticIdentity(), &TActionBarColorMap::StaticClass(), {}, {}, TClassConstruction::Concrete,
			{ { "Color", TColorValue{ TRgbColor{ 0, 0, 0 } } }, { "FontColor", TColorValue{ TRgbColor{ 255, 255, 255 } } },
				{ "MenuColor", TColorValue{ TRgbColor{ 0, 0, 0 } } }, { "SelectedColor", TColorValue{ TRgbColor{ 64, 64, 64 } } },
				{ "SelectedFontColor", TColorValue{ TRgbColor{ 255, 255, 255 } } }, { "DisabledFontColor", TColorValue{ TSystemColor::GrayText } },
				{ "BtnFrameColor", TColorValue{ TRgbColor{ 96, 96, 96 } } }, { "HotColor", TColorValue{ TRgbColor{ 64, 64, 64 } } },
				{ "MenuBorderColor", TColorValue{ TRgbColor{ 96, 96, 96 } } }, { "SeparatorColor", TColorValue{ TRgbColor{ 96, 96, 96 } } },
				{ "GutterColor", TColorValue{ TRgbColor{ 0, 0, 0 } } }, { "GlyphColor", TColorValue{ TRgbColor{ 255, 255, 255 } } },
				{ "SelectedGlyphColor", TColorValue{ TRgbColor{ 255, 255, 255 } } }, { "CheckedColor", TColorValue{ TRgbColor{ 64, 64, 64 } } },
				{ "CheckedFrameColor", TColorValue{ TRgbColor{ 96, 96, 96 } } }, { "CheckMarkColor", TColorValue{ TRgbColor{ 255, 255, 255 } } },
				{ "SelectedCheckMarkColor", TColorValue{ TRgbColor{ 255, 255, 255 } } },
				{ "SelectedCheckedColor", TColorValue{ TRgbColor{ 64, 64, 64 } } }, { "SeparatorAccentColor", TColorValue{ TRgbColor{ 0, 0, 0 } } } },
			{}, {}, nullptr, nullptr, nullptr);
	}();
	return Type;
}

namespace Detail
{
	TColorValue PaletteColor(COLORREF Value)
	{
		return TRgbColor{ GetRValue(Value), GetGValue(Value), GetBValue(Value) };
	}

	// The bar inherits ControlFace so it shares the background of adjacent panels.
	// The palette supplies the text and the top-level item
	// under the pointer; the dropdown face, frame, icon column and disabled text;
	// the item under the pointer; separator lines from the toolbar keys; check
	// marks with their boxes at rest and under the pointer; and the arrows.
	using TMapColorGetter = TColorValue (TActionBarColorMap::*)() const;

	template<class Visitor>
	void VisitCommandColors(const TDockPalette::TCommandBar& Bar, Visitor&& Visit)
	{
		Visit("FontColor", &TActionBarColorMap::GetFontColor, &TActionBarColorMap::SetFontColor, Bar.MenuDefault.Text);
		Visit("MenuColor", &TActionBarColorMap::GetMenuColor, &TActionBarColorMap::SetMenuColor, Bar.MenuPopupDefault.BackgroundTop);
		Visit("SelectedColor", &TActionBarColorMap::GetSelectedColor, &TActionBarColorMap::SetSelectedColor, Bar.MenuPopupHovered.ItemBackground);
		Visit("SelectedFontColor", &TActionBarColorMap::GetSelectedFontColor, &TActionBarColorMap::SetSelectedFontColor,
			Bar.MenuTopLevelHeaderHovered.Text);
		Visit("DisabledFontColor", &TActionBarColorMap::GetDisabledFontColor, &TActionBarColorMap::SetDisabledFontColor, Bar.MenuPopupDisabled.Text);
		Visit("BtnFrameColor", &TActionBarColorMap::GetBtnFrameColor, &TActionBarColorMap::SetBtnFrameColor, Bar.ToolbarButtonPressed.Border);
		Visit("HotColor", &TActionBarColorMap::GetHotColor, &TActionBarColorMap::SetHotColor, Bar.MenuTopLevelHeaderHovered.Background);
		Visit("MenuBorderColor", &TActionBarColorMap::GetMenuBorderColor, &TActionBarColorMap::SetMenuBorderColor, Bar.MenuPopupDefault.Border);
		Visit("SeparatorColor", &TActionBarColorMap::GetSeparatorColor, &TActionBarColorMap::SetSeparatorColor, Bar.ToolbarDefault.Separator);
		Visit("GutterColor", &TActionBarColorMap::GetGutterColor, &TActionBarColorMap::SetGutterColor, Bar.MenuPopupDefault.IconBackground);
		Visit("GlyphColor", &TActionBarColorMap::GetGlyphColor, &TActionBarColorMap::SetGlyphColor, Bar.MenuPopupDefault.Arrow);
		Visit(
			"SelectedGlyphColor", &TActionBarColorMap::GetSelectedGlyphColor, &TActionBarColorMap::SetSelectedGlyphColor, Bar.MenuPopupHovered.Arrow);
		Visit("CheckedColor", &TActionBarColorMap::GetCheckedColor, &TActionBarColorMap::SetCheckedColor, Bar.MenuPopupDefault.CheckmarkBackground);
		Visit("CheckedFrameColor", &TActionBarColorMap::GetCheckedFrameColor, &TActionBarColorMap::SetCheckedFrameColor, Bar.MenuPopupDefault.Border);
		Visit("CheckMarkColor", &TActionBarColorMap::GetCheckMarkColor, &TActionBarColorMap::SetCheckMarkColor, Bar.MenuPopupDefault.Checkmark);
		Visit("SelectedCheckMarkColor", &TActionBarColorMap::GetSelectedCheckMarkColor, &TActionBarColorMap::SetSelectedCheckMarkColor,
			Bar.MenuPopupHovered.Checkmark);
		Visit("SelectedCheckedColor", &TActionBarColorMap::GetSelectedCheckedColor, &TActionBarColorMap::SetSelectedCheckedColor,
			Bar.MenuPopupHovered.CheckmarkBackground);
		Visit("SeparatorAccentColor", &TActionBarColorMap::GetSeparatorAccentColor, &TActionBarColorMap::SetSeparatorAccentColor,
			Bar.ToolbarDefault.SeparatorAccent);
	}

	std::vector<TPropertyAssignment> FlatLightColors()
	{
		std::vector<TPropertyAssignment> Values;
		VisitCommandColors(DockLightPalette.CommandBar,
			[&](const char* Name, auto, auto, COLORREF Color)
			{
				Values.emplace_back(Name, PaletteColor(Color));
			});
		return Values;
	}

	TColorValue CommandPaintColor(const TActionBarColorMap& Map, TMapColorGetter Getter)
	{
		const auto Authored = (Map.*Getter)();
		if (DarkModeEnabled() && Map.GetClassIdentity().IsA(TFlatLightColorMap::StaticIdentity()))
		{
			const auto PaletteValue = [&](const auto& Palette)
			{
				std::optional<TColorValue> Color;
				VisitCommandColors(Palette.CommandBar,
					[&](const char*, TMapColorGetter Read, auto, COLORREF Value)
					{
						if (Getter == Read)
							Color = PaletteColor(Value);
					});
				return Color;
			};
			if (PaletteValue(DockLightPalette) == Authored)
				return *PaletteValue(DockDarkPalette);
		}
		return Authored;
	}
} // namespace Detail

const TClassIdentity& TFlatLightColorMap::StaticIdentity()
{
	static const TClassIdentity Id("TFlatLightColorMap", &TActionBarColorMap::StaticIdentity(),
		[]
		{
			auto Traits = TActionBarColorMap::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TFlatLightColorMap::GetClassIdentity() const
{
	return StaticIdentity();
}

TFlatLightColorMap::TFlatLightColorMap(TConstructionKey K)
	: TActionBarColorMap(K)
{
	Detail::VisitCommandColors(Detail::DockLightPalette.CommandBar,
		[&](const char*, auto, auto Set, COLORREF Color)
		{
			(this->*Set)(Detail::PaletteColor(Color));
		});
}

const TClassDescriptor& TFlatLightColorMap::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TActionBarColorMap::StaticClass(), {}, {}, TClassConstruction::Concrete,
		Detail::FlatLightColors(), {}, {}, nullptr, nullptr, nullptr);
	return Type;
}

const TClassIdentity& TCustomActionBar::StaticIdentity()
{
	static const TClassIdentity Id("TCustomActionBar", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 240, 26 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCustomActionBar::GetClassIdentity() const
{
	return StaticIdentity();
}

TComponentRef<TActionBarItem> TCustomActionBar::GetActionBar() const
{
	GetContext().CheckThread();
	return ActionBar_;
}

void TCustomActionBar::SetActionBar(TComponentRef<TActionBarItem> Value)
{
	Detail::TActionBandAccess::Set<TCustomActionBar, &TCustomActionBar::ActionBar_>(*this, Value);
}

const TClassDescriptor& TCustomActionBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCustomActionBar;
		const auto Props = Detail::WithLayoutProperties<63>(std::array{ TPropertyDescriptor(
			"ActionBar", TValueKind::ComponentReference,
			[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetActionBar());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				Detail::DescriptorReceiver<C>(O).SetActionBar(Detail::StoredReferenceValue<TActionBarItem>(V));
			},
			&TActionBarItem::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"ActionBar", {}, TReferenceLoadPhase::Attachments, nullptr, Detail::TActionBandAccess::TWrite<C, &C::ActionBar_>::Prepare)
				.WithCategory(TPropertyCategory::Action)
				.WithReferenceLink(TReferenceLink::Exclusive) });
		auto Defaults =
			Detail::WithLayoutDefaults<63>(std::array<TPropertyAssignment, 3>{ { { "TabStop", true }, { "ActionBar", TComponentRef<TComponent>{} },
											   { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 240, 26 } } } } },
				TAlign::Top);
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), { Props.begin(), Props.end() }, {}, TClassConstruction::Abstract,
			{ Defaults.begin(), Defaults.end() }, {}, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, {},
			Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TActionToolBar::StaticIdentity()
{
	static const TClassIdentity Id("TActionToolBar", &TCustomActionBar::StaticIdentity(),
		[]
		{
			auto Traits = TCustomActionBar::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TActionToolBar::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TActionToolBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TActionToolBar;
		return TClassDescriptor(StaticIdentity(), &TCustomActionBar::StaticClass(), {}, {}, TClassConstruction::Concrete, {}, {}, {}, nullptr,
			nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" });
	}();
	return Type;
}

const TClassIdentity& TActionMainMenuBar::StaticIdentity()
{
	static const TClassIdentity Id("TActionMainMenuBar", &TCustomActionBar::StaticIdentity(),
		[]
		{
			auto Traits = TCustomActionBar::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.TabStop = false;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TActionMainMenuBar::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TActionMainMenuBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TActionMainMenuBar;
		constexpr std::array<std::string_view, 2> Members{ "Font", "UseSystemFont" };
		const TPropertyGroupDescriptor MenuFont(
			"MenuFont", Members,
			[](std::span<const TPropertyValue> V)
			{
				Detail::ValidateFontValue(std::get<TFontValue>(V[0]));
			},
			[](TComponent& Object, std::span<const TPropertyValue> V)
			{
				auto& Bar = Detail::DescriptorReceiver<C>(Object);
				const auto& Font = std::get<TFontValue>(V[0]);
				if (std::get<bool>(V[1]) && std::holds_alternative<TParentFont>(Font))
					Bar.SetUseSystemFont(true);
				else
					Bar.SetFont(Font);
			},
			[](TComponent& Object)
			{
				(void)Detail::DescriptorReceiver<C>(Object);
			},
			[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
			{
				if (Keys.size() != 1)
					return;
				if (Keys.front() == "Font")
					V[1] = false;
				else if (std::get<bool>(V[1]))
					V[0] = TFontValue{ TParentFont{} };
			},
			TPropertyGroupLoadPhase::Ordinary, Detail::TNativeFontAccess::PrepareMenuFont);
		return TClassDescriptor(StaticIdentity(), &TCustomActionBar::StaticClass(),
			{ TPropertyDescriptor(
				  "WindowMenu", TValueKind::ComponentReference,
				  [](const TComponent& O) -> TPropertyValue
				  {
					  return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetWindowMenu());
				  },
				  [](TComponent& O, const TPropertyValue& V)
				  {
					  Detail::DescriptorReceiver<C>(O).SetWindowMenu(Detail::StoredReferenceValue<TActionClientItem>(V));
				  },
				  &TActionClientItem::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
				  [](TComponent& O)
				  {
					  (void)Detail::DescriptorReceiver<C>(O);
				  },
				  L"Heading that lists the frame's document windows.", {}, TReferenceLoadPhase::Attachments, nullptr,
				  Detail::TActionBandAccess::TWrite<C, &C::WindowMenu_>::Prepare, {}, TReferenceDeletion::Clear)
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, bool, &C::GetUseSystemFont, &C::SetUseSystemFont>(
					"UseSystemFont", nullptr, TPropertyRole::PersistentValue, nullptr, L"Use the Windows menu font for headings and dropdowns.")
					.WithCategory(TPropertyCategory::Appearance) },
			{ MakeEvent<C, &C::GetOnPopup>("OnPopup", L"Before the bar opens the dropdown of a heading.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, { { "TabStop", false }, { "UseSystemFont", true }, { "WindowMenu", TComponentRef<TComponent>{} } },
			{ MenuFont }, {}, nullptr, nullptr, Detail::ValidateDocumentMenuBar, std::array<std::string_view, 1>{ "Caption" });
	}();
	return Type;
}

const TClassIdentity& TPopupActionBar::StaticIdentity()
{
	static const TClassIdentity Id("TPopupActionBar", &TContextMenu::StaticIdentity());
	return Id;
}

const TClassIdentity& TPopupActionBar::GetClassIdentity() const
{
	return StaticIdentity();
}

TComponentRef<TActionBarItem> TPopupActionBar::GetActionBar() const
{
	GetContext().CheckThread();
	return ActionBar_;
}

void TPopupActionBar::SetActionBar(TComponentRef<TActionBarItem> Value)
{
	Detail::TActionBandAccess::Set<TPopupActionBar, &TPopupActionBar::ActionBar_>(*this, Value);
}

const TClassDescriptor& TPopupActionBar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TPopupActionBar;
		return TClassDescriptor(StaticIdentity(), &TContextMenu::StaticClass(),
			{ TPropertyDescriptor(
				"ActionBar", TValueKind::ComponentReference,
				[](const TComponent& O) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetActionBar());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<C>(O).SetActionBar(Detail::StoredReferenceValue<TActionBarItem>(V));
				},
				&TActionBarItem::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<C>(O);
				},
				L"ActionBar", {}, TReferenceLoadPhase::Attachments, nullptr, Detail::TActionBandAccess::TWrite<C, &C::ActionBar_>::Prepare)
					.WithCategory(TPropertyCategory::Action)
					.WithReferenceLink(TReferenceLink::Exclusive) },
			{}, TClassConstruction::Concrete, { { "ActionBar", TComponentRef<TComponent>{} } }, {}, {}, nullptr, Detail::ButtonItemChildren, nullptr);
	}();
	return Type;
}

void TCompiledFormWrites::MenuFont(TActionMainMenuBar& Control, const TFontValue& Font, bool UseSystemFont)
{
	using namespace Detail;
	if (UseSystemFont && std::holds_alternative<TParentFont>(Font))
		Control.SetUseSystemFont(true);
	else
		Control.SetFont(Font);
}
