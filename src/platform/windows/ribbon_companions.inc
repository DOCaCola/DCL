namespace Detail
{
	// Ribbon editors belong to a group; the header bars appear once on a ribbon.
	template<class C, class Parent>
	void ValidateRibbonChild(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		if (!N.Parent)
			return;
		if (!G.Find(*N.Parent).RequireClass("RibbonParent").IsA(Parent::StaticIdentity()))
			throw TComponentGraphError(TComponentGraphErrorKind::Ownership, N.Id, "Parent",
				std::same_as<Parent, TRibbon> ? "A ribbon header bar requires a TRibbon parent." : "A ribbon editor requires a TRibbonGroup parent.");
		if constexpr (std::same_as<Parent, TRibbon>)
		{
			for (const auto& Other : G.Nodes)
			{
				if (Other.Id == N.Id || Other.Parent != N.Parent || !Other.IsClassAvailable())
					continue;
				if (Other.RequireClass("RibbonParent").IsA(C::StaticIdentity()))
					throw TComponentGraphError(TComponentGraphErrorKind::Ownership, N.Id, "Parent", "A ribbon hosts this bar only once.");
			}
		}
	}

	template<class C>
	void CheckSingleHeader(const C& Bar, TWinControl* Parent)
	{
		if (!Parent)
			return;
		if (!Parent->GetClassIdentity().IsA(TRibbon::StaticIdentity()))
			throw std::invalid_argument(std::string(C::StaticIdentity().GetName()) + " requires a TRibbon parent.");
		for (std::size_t I = 0; I < Parent->GetControlCount(); ++I)
		{
			auto& Other = Parent->GetControl(I);
			if (&Other != &Bar && Other.GetClassIdentity().IsA(C::StaticIdentity()))
				throw std::invalid_argument("A ribbon hosts this bar only once.");
		}
	}

	void CheckRibbonEditorParent(std::string_view Class, TWinControl* Parent)
	{
		if (Parent && !Parent->GetClassIdentity().IsA(TRibbonGroup::StaticIdentity()))
			throw std::invalid_argument(std::string(Class) + " requires a TRibbonGroup parent.");
	}

	void ValidateScreenTipText(const TPropertyValue& V)
	{
		TCommandAccess::Text(std::get<std::wstring>(V), false);
	}
} // namespace Detail

TComponentRef<TScreenTipsManager> TRibbon::GetScreenTipsManager() const
{
	GetContext().CheckThread();
	return ScreenTipsManager_;
}

void TRibbon::SetScreenTipsManager(TComponentRef<TScreenTipsManager> Value)
{
	CheckMutable();
	if (Value)
		CheckRelationship(*Value.Get());
	ScreenTipsManager_ = Value;
}

const TClassIdentity& TRibbonComboBox::StaticIdentity()
{
	static const TClassIdentity Id("TRibbonComboBox", &TComboBox::StaticIdentity());
	return Id;
}

const TClassIdentity& TRibbonComboBox::GetClassIdentity() const
{
	return StaticIdentity();
}

void TRibbonComboBox::ValidateVisualParent(TWinControl* Parent) const
{
	TComboBox::ValidateVisualParent(Parent);
	Detail::CheckRibbonEditorParent("TRibbonComboBox", Parent);
}

const TClassDescriptor& TRibbonComboBox::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TComboBox::StaticClass(), {}, {}, TClassConstruction::Concrete, {}, {}, {}, nullptr,
		nullptr, Detail::ValidateRibbonChild<TRibbonComboBox, TRibbonGroup>);
	return Type;
}

const TClassIdentity& TRibbonSpinEdit::StaticIdentity()
{
	static const TClassIdentity Id("TRibbonSpinEdit", &TNumericUpDown::StaticIdentity());
	return Id;
}

const TClassIdentity& TRibbonSpinEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

void TRibbonSpinEdit::ValidateVisualParent(TWinControl* Parent) const
{
	TNumericUpDown::ValidateVisualParent(Parent);
	Detail::CheckRibbonEditorParent("TRibbonSpinEdit", Parent);
}

const TClassDescriptor& TRibbonSpinEdit::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TNumericUpDown::StaticClass(), {}, {}, TClassConstruction::Concrete, {}, {}, {}, nullptr,
		nullptr, Detail::ValidateRibbonChild<TRibbonSpinEdit, TRibbonGroup>);
	return Type;
}

TRibbonApplicationMenuBar::TRibbonApplicationMenuBar(TConstructionKey Key)
	: TCustomActionBar(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 64, 26 });
	SetAlign(TAlign::None);
}

const TClassIdentity& TRibbonApplicationMenuBar::StaticIdentity()
{
	static const TClassIdentity Id("TRibbonApplicationMenuBar", &TCustomActionBar::StaticIdentity(),
		[]
		{
			auto Traits = TCustomActionBar::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 64, 26 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TRibbonApplicationMenuBar::GetClassIdentity() const
{
	return StaticIdentity();
}

void TRibbonApplicationMenuBar::ValidateVisualParent(TWinControl* Parent) const
{
	TCustomActionBar::ValidateVisualParent(Parent);
	Detail::CheckSingleHeader(*this, Parent);
}

void TRibbonApplicationMenuBar::Paint(HDC Dc, const RECT& Clip)
{
	Detail::TRibbonAccess::PaintHeader(*this, Dc,
		[&](HDC Target)
		{
			TCustomActionBar::Paint(Target, Clip);
		});
}

const TClassDescriptor& TRibbonApplicationMenuBar::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TCustomActionBar::StaticClass(), {}, {}, TClassConstruction::Concrete,
		{ { "Align", static_cast<std::int64_t>(TAlign::None) }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 64, 26 } } } }, {}, {},
		nullptr, nullptr, Detail::ValidateRibbonChild<TRibbonApplicationMenuBar, TRibbon>);
	return Type;
}

TRibbonQuickAccessToolbar::TRibbonQuickAccessToolbar(TConstructionKey Key)
	: TCustomActionBar(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 120, 26 });
	SetAlign(TAlign::None);
}

const TClassIdentity& TRibbonQuickAccessToolbar::StaticIdentity()
{
	static const TClassIdentity Id("TRibbonQuickAccessToolbar", &TCustomActionBar::StaticIdentity(),
		[]
		{
			auto Traits = TCustomActionBar::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 120, 26 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TRibbonQuickAccessToolbar::GetClassIdentity() const
{
	return StaticIdentity();
}

void TRibbonQuickAccessToolbar::ValidateVisualParent(TWinControl* Parent) const
{
	TCustomActionBar::ValidateVisualParent(Parent);
	Detail::CheckSingleHeader(*this, Parent);
}

void TRibbonQuickAccessToolbar::Paint(HDC Dc, const RECT& Clip)
{
	Detail::TRibbonAccess::PaintHeader(*this, Dc,
		[&](HDC Target)
		{
			TCustomActionBar::Paint(Target, Clip);
		});
}

const TClassDescriptor& TRibbonQuickAccessToolbar::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TCustomActionBar::StaticClass(), {}, {}, TClassConstruction::Concrete,
		{ { "Align", static_cast<std::int64_t>(TAlign::None) }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 120, 26 } } } }, {}, {},
		nullptr, nullptr, Detail::ValidateRibbonChild<TRibbonQuickAccessToolbar, TRibbon>);
	return Type;
}

bool TRibbonGroup::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_MOUSELEAVE && ButtonHot_)
	{
		ButtonHot_ = false;
		Invalidate();
	}
	if (Message != Detail::RibbonLayoutMessage())
		return TCustomActionBar::NativeMessage(Message, WParam, LParam, Result);
	if (GetParent() && !Open_)
	{
		Detail::TLayoutAccess::Request(*GetParent(), false);
		Detail::TLayoutAccess::Flush(*GetParent());
	}
	// Command captions changed the item rectangles that host the group's editors.
	Detail::TLayoutAccess::Request(*this, false);
	Detail::TLayoutAccess::Flush(*this);
	Result = 0;
	return true;
}

const TClassIdentity& TScreenTipsManager::StaticIdentity()
{
	static const TClassIdentity Id("TScreenTipsManager", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TScreenTipsManager::GetClassIdentity() const
{
	return StaticIdentity();
}

TScreenTipItem& TScreenTipsManager::AddScreenTip()
{
	return Adopt(MakeComponent<TScreenTipItem>(GetConstructionContext()));
}

std::wstring_view TScreenTipsManager::GetFooter() const
{
	GetContext().CheckThread();
	return Footer_;
}

void TScreenTipsManager::SetFooter(std::wstring_view Value)
{
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	Footer_ = Value;
}

const TClassDescriptor& TScreenTipsManager::StaticClass()
{
	using C = TScreenTipsManager;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ MakeProperty<C, std::wstring, &C::GetFooter, &C::SetFooter>("Footer", nullptr, TPropertyRole::PersistentValue,
			Detail::ValidateScreenTipText, L"Text shown at the bottom of every screen tip.", {}, Detail::PrepareRibbonField<C, &C::Footer_>)
				.WithCategory(TPropertyCategory::Appearance) },
		{}, TClassConstruction::Concrete, { { "Footer", std::wstring{} } });
	return Type;
}

const TClassIdentity& TScreenTipItem::StaticIdentity()
{
	static const TClassIdentity Id("TScreenTipItem", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TScreenTipItem::GetClassIdentity() const
{
	return StaticIdentity();
}

TComponentRef<TAction> TScreenTipItem::GetAction() const
{
	GetContext().CheckThread();
	return Action_;
}

void TScreenTipItem::SetAction(TComponentRef<TAction> Value)
{
	CheckMutable();
	if (Value)
		CheckRelationship(*Value.Get());
	Action_ = Value;
}

std::wstring_view TScreenTipItem::GetHeader() const
{
	GetContext().CheckThread();
	return Header_;
}

void TScreenTipItem::SetHeader(std::wstring_view Value)
{
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	Header_ = Value;
}

std::wstring_view TScreenTipItem::GetDescription() const
{
	GetContext().CheckThread();
	return Description_;
}

void TScreenTipItem::SetDescription(std::wstring_view Value)
{
	CheckMutable();
	Detail::TCommandAccess::Text(Value, false);
	Description_ = Value;
}

const TClassDescriptor& TScreenTipItem::StaticClass()
{
	using C = TScreenTipItem;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ Detail::RibbonReference<C, TAction, &C::GetAction, &C::SetAction, &C::Action_>("Action", L"Action whose commands show this screen tip."),
			MakeProperty<C, std::wstring, &C::GetHeader, &C::SetHeader>("Header", nullptr, TPropertyRole::PersistentValue,
				Detail::ValidateScreenTipText, L"Bold title of the screen tip; the command caption when empty.", {},
				Detail::PrepareRibbonField<C, &C::Header_>)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<C, std::wstring, &C::GetDescription, &C::SetDescription>("Description", nullptr, TPropertyRole::PersistentValue,
				Detail::ValidateScreenTipText, L"Body text of the screen tip.", {}, Detail::PrepareRibbonField<C, &C::Description_>)
				.WithCategory(TPropertyCategory::Appearance) },
		{}, TClassConstruction::Concrete,
		{ { "Action", TComponentRef<TComponent>{} }, { "Header", std::wstring{} }, { "Description", std::wstring{} } }, {}, {},
		[](const TClassDescriptor& Owner)
		{
			if (!Owner.IsA(TScreenTipsManager::StaticIdentity()))
				throw std::invalid_argument("A screen tip belongs to a screen tips manager.");
		});
	return Type;
}

TScreenTipsPopup::TScreenTipsPopup(TConstructionKey Key)
	: TComponent(Key)
{
	Detail::AttachScreenTips(GetContext());
}

const TClassIdentity& TScreenTipsPopup::StaticIdentity()
{
	static const TClassIdentity Id("TScreenTipsPopup", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TScreenTipsPopup::GetClassIdentity() const
{
	return StaticIdentity();
}

TComponentRef<TControl> TScreenTipsPopup::GetAssociate() const
{
	GetContext().CheckThread();
	return Associate_;
}

void TScreenTipsPopup::SetAssociate(TComponentRef<TControl> Value)
{
	CheckMutable();
	if (Value)
		CheckRelationship(*Value.Get());
	Associate_ = Value;
}

TComponentRef<TScreenTipsManager> TScreenTipsPopup::GetScreenTipManager() const
{
	GetContext().CheckThread();
	return ScreenTipManager_;
}

void TScreenTipsPopup::SetScreenTipManager(TComponentRef<TScreenTipsManager> Value)
{
	CheckMutable();
	if (Value)
		CheckRelationship(*Value.Get());
	ScreenTipManager_ = Value;
}

TComponentRef<TScreenTipItem> TScreenTipsPopup::GetScreenTip() const
{
	GetContext().CheckThread();
	return ScreenTip_;
}

void TScreenTipsPopup::SetScreenTip(TComponentRef<TScreenTipItem> Value)
{
	CheckMutable();
	if (Value)
		CheckRelationship(*Value.Get());
	ScreenTip_ = Value;
}

const TClassDescriptor& TScreenTipsPopup::StaticClass()
{
	using C = TScreenTipsPopup;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ Detail::RibbonReference<C, TControl, &C::GetAssociate, &C::SetAssociate, &C::Associate_>(
			  "Associate", L"Control that shows the screen tip when hovered."),
			Detail::RibbonReference<C, TScreenTipsManager, &C::GetScreenTipManager, &C::SetScreenTipManager, &C::ScreenTipManager_>(
				"ScreenTipManager", L"Manager supplying the screen tip footer."),
			Detail::RibbonReference<C, TScreenTipItem, &C::GetScreenTip, &C::SetScreenTip, &C::ScreenTip_>(
				"ScreenTip", L"Screen tip shown for the associated control.") },
		{}, TClassConstruction::Concrete,
		{ { "Associate", TComponentRef<TComponent>{} }, { "ScreenTipManager", TComponentRef<TComponent>{} },
			{ "ScreenTip", TComponentRef<TComponent>{} } });
	return Type;
}
