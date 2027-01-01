namespace Detail
{
	void RefreshRibbonPart(TComponent& O)
	{
		if (!O.GetClassIdentity().IsA(TWinControl::StaticIdentity()))
			return;
		auto& Control = static_cast<TWinControl&>(O);
		auto* Window = Control.GetClassIdentity().IsA(TRibbonPage::StaticIdentity()) ? Control.GetParent() : &Control;
		if (Window && Window->GetHandle())
			InvalidateRect(Window->GetHandle(), nullptr, FALSE);
	}

	template<class C, auto Field>
	std::unique_ptr<TPreparedPropertyWrite> PrepareRibbonField(TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		auto& Slot = DescriptorReceiver<C>(O).*Field;
		using T = std::remove_cvref_t<decltype(Slot)>;
		const auto& Value = Values.front();
		const auto Next = [&]() -> T
		{
			if constexpr (requires(T V) { V.GetIdentity(); })
				return StoredReferenceValue<std::remove_pointer_t<decltype(Slot.Get())>>(Value);
			else if constexpr (std::same_as<T, bool>)
				return std::get<bool>(Value);
			else if constexpr (std::is_enum_v<T> || std::is_integral_v<T>)
				return static_cast<T>(std::get<std::int64_t>(Value));
			else
				return std::get<T>(Value);
		}();
		return std::make_unique<TPreparedStoredField<T, RefreshRibbonPart>>(O, Slot, Next);
	}

	template<class C, class Target, auto Get, auto Set, auto Field>
	TPropertyDescriptor RibbonReference(std::string_view Key, std::wstring_view Description)
	{
		return TPropertyDescriptor(
			Key, TValueKind::ComponentReference,
			[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>((DescriptorReceiver<C>(O).*Get)());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				(DescriptorReceiver<C>(O).*Set)(StoredReferenceValue<Target>(V));
			},
			&Target::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)DescriptorReceiver<C>(O);
			},
			Description, {}, TReferenceLoadPhase::References, nullptr, PrepareRibbonField<C, Field>, {}, TReferenceDeletion::Clear);
	}

	template<class C, auto Field>
	TPropertyDescriptor RibbonTipProperty()
	{
		return MakeProperty<C, std::wstring, &C::GetKeyTip, &C::SetKeyTip>("KeyTip", nullptr, TPropertyRole::PersistentValue, ValidateActionKeyTip,
			L"Keyboard sequence shown in ribbon mode.", {}, PrepareRibbonField<C, Field>)
			.WithCategory(TPropertyCategory::Behavior);
	}

	void CheckRibbonRows(std::int64_t Value)
	{
		if (Value < 1 || Value > 3)
			throw std::out_of_range("A ribbon group has one to three rows.");
	}
}

void TRibbon::NativeHandleCreated()
{
	Detail::TRibbonAccess::RequestFrame(*this);
}

bool TRibbon::PaintBufferedClient(HDC Dc)
{
	Detail::TRibbonAccess::PaintClient(*this, Dc);
	return true;
}

namespace Detail
{
	struct TRibbonFrame final : TFramePresentation
	{
		bool IsMenu(const TControl& C) const override
		{
			return C.GetClassIdentity().IsA(TRibbon::StaticIdentity());
		}

		bool MenuKey(TWinControl& Menu, HWND Input, UINT M, WPARAM W, LPARAM L) const override
		{
			return TRibbonAccess::Route(static_cast<TRibbon&>(Menu), Input, M, W, L);
		}

		std::optional<LRESULT> Message(TForm& Form, HWND Window, UINT M, WPARAM W, LPARAM L) const override
		{
			return TRibbonAccess::FormMessage(Form, Window, M, W, L);
		}

		void Refresh(TForm& Form) const override
		{
			TRibbonAccess::RefreshFormFrame(Form, false);
		}
	};
}

TRibbon::TRibbon(TConstructionKey Key)
	: TPageControl(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 480, 143 });
	static const Detail::TRibbonFrame Frame;
	const auto Session = ExistingSession(GetContext());
	Session->FramePresentation = &Frame;
	Detail::AttachMenuInteraction(*Session);
	Detail::AttachScreenTips(GetContext());
	SetAlign(TAlign::Top);
}

TRibbonPage& TRibbon::AddPage(std::wstring_view Caption)
{
	auto Page = MakeComponent<TRibbonPage>(GetConstructionContext());
	Page->SetCaption(Caption);
	return Adopt(std::move(Page));
}

TComponentRef<TActionManager> TRibbon::GetActionManager() const
{
	GetContext().CheckThread();
	return ActionManager_;
}

void TRibbon::SetActionManager(TComponentRef<TActionManager> Value)
{
	CheckMutable();
	if (Value)
		CheckRelationship(*Value.Get());
	ActionManager_ = Value;
}

bool TRibbon::GetKeyTipsVisible() const
{
	GetContext().CheckThread();
	return Level_ != TLevel::Off;
}

void TRibbon::ValidateVisible(bool Value) const
{
	TPageControl::ValidateVisible(Value);
	auto* F = Detail::ParentForm(*const_cast<TRibbon*>(this));
	if (Value && F && (F->GetMainMenu() || Detail::FindActionMenu(*F, this)))
		throw std::invalid_argument("Only one active main menu is allowed on a form.");
}

const TClassIdentity& TRibbon::StaticIdentity()
{
	static const TClassIdentity Id("TRibbon", &TPageControl::StaticIdentity(),
		[]
		{
			auto Traits = TPageControl::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, true };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 480, 143 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TRibbon::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TRibbon::StaticClass()
{
	using C = TRibbon;
	static const TClassDescriptor Type(StaticIdentity(), &TPageControl::StaticClass(),
		{ Detail::RibbonReference<C, TScreenTipsManager, &C::GetScreenTipsManager, &C::SetScreenTipsManager, &C::ScreenTipsManager_>(
			  "ScreenTipsManager", L"Screen tips for ribbon commands."),
			TPropertyDescriptor(
				"ActionManager", TValueKind::ComponentReference,
				[](const TComponent& O) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetActionManager());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<C>(O).SetActionManager(Detail::StoredReferenceValue<TActionManager>(V));
				},
				&TActionManager::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)Detail::DescriptorReceiver<C>(O);
				},
				L"Manager used to create ribbon action bars.", {}, TReferenceLoadPhase::References, nullptr,
				Detail::PrepareRibbonField<C, &C::ActionManager_>, {}, TReferenceDeletion::Clear)
				.WithCategory(TPropertyCategory::Action),
			MakeProperty<C, bool, &C::GetUseCustomFrame, &C::SetUseCustomFrame>("UseCustomFrame", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Draws the application menu, the Quick Access Toolbar and the title in the form caption.", {},
				Detail::PrepareRibbonField<C, &C::UseCustomFrame_>)
				.WithCategory(TPropertyCategory::Appearance) },
		{}, TClassConstruction::Concrete,
		{ { "ScreenTipsManager", TComponentRef<TComponent>{} }, { "ActionManager", TComponentRef<TComponent>{} }, { "UseCustomFrame", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 480, 143 } } }, { "Align", static_cast<std::int64_t>(TAlign::Top) } },
		{}, {}, nullptr, nullptr, Detail::ValidateMainActionBar, std::array<std::string_view, 1>{ "TabPosition" },
		[]
		{
			auto Layout = TPageControl::StaticClass().GetLayoutCapabilities();
			Layout.ManagesChildren = true;
			return Layout;
		}());
	return Type;
}

const TClassIdentity& TRibbonPage::StaticIdentity()
{
	static const TClassIdentity Id("TRibbonPage", &TTabSheet::StaticIdentity());
	return Id;
}

const TClassIdentity& TRibbonPage::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TRibbonPage::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TTabSheet::StaticClass(),
		{ Detail::RibbonTipProperty<TRibbonPage, &TRibbonPage::KeyTip_>() }, {}, TClassConstruction::Concrete, { { "KeyTip", std::wstring{} } });
	return Type;
}

std::wstring_view TRibbonPage::GetKeyTip() const
{
	GetContext().CheckThread();
	return KeyTip_;
}

void TRibbonPage::SetKeyTip(std::wstring_view Value)
{
	CheckMutable();
	Detail::CheckActionKeyTip(Value);
	KeyTip_ = Value;
	Detail::RefreshRibbonPart(*this);
}

TRibbonGroup& TRibbonPage::AddGroup(std::wstring_view Caption)
{
	auto Group = MakeComponent<TRibbonGroup>(GetConstructionContext());
	Group->SetCaption(Caption);
	Group->SetParent(this);
	return Adopt(std::move(Group));
}

std::optional<TCustomActionBar::TButtonGroupLayout> TRibbonGroup::ButtonGroupLayout() const
{
	return TButtonGroupLayout{ GetRows(), GetGroupAlign() == TRibbonGroupAlign::Horizontal, Detail::TRibbonAccess::Footer(*this).top };
}

void TRibbonGroup::ItemsResized() const noexcept
{
	PostMessageW(GetHandle(), Detail::RibbonLayoutMessage(), 0, 0);
}

TRibbonGroup::TRibbonGroup(TConstructionKey Key)
	: TCustomActionBar(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 160, 88 });
	SetAlign(TAlign::Left);
}

void TRibbonGroup::ValidateVisualParent(TWinControl* Parent) const
{
	TCustomActionBar::ValidateVisualParent(Parent);
	if (Parent && !Parent->GetClassIdentity().IsA(TRibbonPage::StaticIdentity()))
		throw std::invalid_argument("A ribbon group belongs on a ribbon page.");
}

std::wstring_view TRibbonGroup::GetKeyTip() const
{
	GetContext().CheckThread();
	return KeyTip_;
}

void TRibbonGroup::SetKeyTip(std::wstring_view Value)
{
	CheckMutable();
	Detail::CheckActionKeyTip(Value);
	KeyTip_ = Value;
	Invalidate();
}

int TRibbonGroup::GetRows() const
{
	GetContext().CheckThread();
	return Rows_;
}

void TRibbonGroup::SetRows(int Value)
{
	CheckMutable();
	Detail::CheckRibbonRows(Value);
	Rows_ = Value;
	if (GetHandle())
		ItemsResized();
	Invalidate();
}

TRibbonGroupAlign TRibbonGroup::GetGroupAlign() const
{
	GetContext().CheckThread();
	return GroupAlign_;
}

void TRibbonGroup::SetGroupAlign(TRibbonGroupAlign Value)
{
	CheckMutable();
	if (Value != TRibbonGroupAlign::Vertical && Value != TRibbonGroupAlign::Horizontal)
		throw std::invalid_argument("Unknown ribbon group alignment.");
	GroupAlign_ = Value;
	if (GetHandle())
		ItemsResized();
	Invalidate();
}

TComponentRef<TAction> TRibbonGroup::GetDialogAction() const
{
	GetContext().CheckThread();
	return DialogAction_;
}

void TRibbonGroup::SetDialogAction(TComponentRef<TAction> Value)
{
	CheckMutable();
	if (Value)
		CheckRelationship(*Value.Get());
	DialogAction_ = Value;
	Invalidate();
}

const TClassIdentity& TRibbonGroup::StaticIdentity()
{
	static const TClassIdentity Id("TRibbonGroup", &TCustomActionBar::StaticIdentity(),
		[]
		{
			auto Traits = TCustomActionBar::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, true, false, false, false };
			Traits.Layout = { 63, true, true, true, true };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 160, 88 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TRibbonGroup::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TRibbonGroup::StaticClass()
{
	using C = TRibbonGroup;
	static const TClassDescriptor Type = []
	{
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"Vertical" }, TPropertyChoice{ std::int64_t{ 1 }, L"Horizontal" } };
		return TClassDescriptor(
			StaticIdentity(), &TCustomActionBar::StaticClass(),
			{ Detail::RibbonTipProperty<C, &C::KeyTip_>(),
				MakeProperty<C, std::int64_t, &C::GetRows, &C::SetRows>(
					"Rows", nullptr, TPropertyRole::PersistentValue,
					[](const TPropertyValue& V)
					{
						Detail::CheckRibbonRows(std::get<std::int64_t>(V));
					},
					L"Number of command rows.", {}, Detail::PrepareRibbonField<C, &C::Rows_>)
					.WithCategory(TPropertyCategory::Data),
				TPropertyDescriptor(
					"GroupAlign", TValueKind::Integer,
					[](const TComponent& O) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).GetGroupAlign());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetGroupAlign(static_cast<TRibbonGroupAlign>(std::get<std::int64_t>(V)));
					},
					nullptr, TPropertyRole::PersistentValue,
					[](const TPropertyValue& V)
					{
						auto N = std::get<std::int64_t>(V);
						if (N < 0 || N > 1)
							throw std::invalid_argument("Unknown group alignment.");
					},
					nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"Direction in which commands fill the group.", Choices, TReferenceLoadPhase::References, nullptr,
					Detail::PrepareRibbonField<C, &C::GroupAlign_>)
					.WithCategory(TPropertyCategory::Layout),
				TPropertyDescriptor(
					"DialogAction", TValueKind::ComponentReference,
					[](const TComponent& O) -> TPropertyValue
					{
						return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetDialogAction());
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetDialogAction(Detail::StoredReferenceValue<TAction>(V));
					},
					&TAction::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
					[](TComponent& O)
					{
						(void)Detail::DescriptorReceiver<C>(O);
					},
					L"Action invoked by the group dialog launcher.", {}, TReferenceLoadPhase::References, nullptr,
					Detail::PrepareRibbonField<C, &C::DialogAction_>, {}, TReferenceDeletion::Clear)
					.WithCategory(TPropertyCategory::Action) },
			{}, TClassConstruction::Concrete,
			{ { "KeyTip", std::wstring{} }, { "Rows", std::int64_t{ 3 } }, { "GroupAlign", std::int64_t{ 0 } },
				{ "DialogAction", TComponentRef<TComponent>{} }, { "Align", static_cast<std::int64_t>(TAlign::Left) },
				{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 160, 88 } } } },
			{}, TVisualCapabilities{ true, true, false }, nullptr, nullptr,
			[](const TComponentGraphNode& N, const TComponentGraphView& G)
			{
				if (N.Parent && !G.Find(*N.Parent).RequireClass("RibbonGroup").IsA(TRibbonPage::StaticIdentity()))
					throw TComponentGraphError(TComponentGraphErrorKind::Ownership, N.Id, "Parent", "A ribbon group belongs on a ribbon page.");
			},
			{},
			[]
			{
				auto Layout = TCustomActionBar::StaticClass().GetLayoutCapabilities();
				Layout.ManagesChildren = true;
				return Layout;
			}());
	}();
	return Type;
}

#include "ribbon_companions.inc"
#include "ribbon_popup.inc"
#include "ribbon_keyboard.inc"
#include "ribbon_frame.inc"

bool TRibbon::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if ((PagePopup_ || GroupPopup_) && (Message == WM_SIZE || Message == WM_MOVE || (Message == WM_SHOWWINDOW && !WParam)))
		Detail::TRibbonAccess::ClosePopup(*this);
	if (Minimized_ && Message == WM_LBUTTONDOWN && GetMode() == TCreationMode::Runtime)
	{
		const auto Index = Detail::TabAt(*this, { GET_X_LPARAM(LParam), GET_Y_LPARAM(LParam) });
		if (Index)
		{
			const TComponentRef<TRibbon> Self(*this);
			const bool Handled = TPageControl::NativeMessage(Message, WParam, LParam, Result);
			if (Self && Minimized_ && GetActivePage() && SendMessageW(GetHandle(), TCM_GETCURSEL, 0, 0) == *Index)
				Detail::TRibbonAccess::ShowPage(*this);
			return Handled;
		}
	}
	if (Message == WM_PAINT && Detail::TNativeFontAccess::HasView(*this))
	{
		Result = Detail::TCustomAccess::PaintWindow(*this, GetHandle());
		return true;
	}
	if (Message == WM_PRINT && (LParam & PRF_CLIENT))
	{
		Detail::TRibbonAccess::PaintClient(*this, reinterpret_cast<HDC>(WParam), true);
		if (LParam & PRF_CHILDREN)
			DefSubclassProc(GetHandle(), Message, WParam, LParam & ~PRF_CLIENT);
		Result = 0;
		return true;
	}
	if (const auto Handled = Detail::TRibbonAccess::TabMessage(*this, GetHandle(), Message, WParam, LParam))
	{
		Result = *Handled;
		return true;
	}

	return TPageControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TRibbon::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	const auto Areas = Detail::TRibbonAccess::Areas(*this, Layout.Client, Layout.Dpi);
	const auto& Header = Areas.Header;
	const auto& Body = Areas.Body;
	LONG Left = Header.left;
	for (const auto* Type : { &TRibbonApplicationMenuBar::StaticIdentity(), &TRibbonQuickAccessToolbar::StaticIdentity() })
		for (auto* Child : Layout.Children)
		{
			if (!Child->GetClassIdentity().IsA(*Type))
				continue;
			const auto Geometry = Layout.GeometryOf(*Child);
			const int Width = Detail::TLayoutAccess::UnscrolledGeometry(*Child, Geometry, Layout.Dpi).Width;
			Layout.Place(*Child, Geometry, { Left, Header.top, Width, Header.bottom - Header.top });
			Left = Detail::TLayoutAccess::Checked(static_cast<std::int64_t>(Left) + Width);
		}
	const TPixelBounds Page{ Body.left, Body.top, std::max(0L, Body.right - Body.left), std::max(0L, Body.bottom - Body.top) };
	for (auto* Child : Layout.Children)
		if (Child->GetClassIdentity().IsA(TTabSheet::StaticIdentity()) && (!PagePopup_ || PagePopup_->Child.Get() != Child))
			Layout.Place(*Child, Child->GetGeometry(), Page);
	return true;
}

bool TRibbonGroup::ArrangeHostedChildren(Detail::THostedLayout& Layout)
{
	if (Compact_ && !Open_)
		return true;
	for (auto* Child : Layout.Children)
	{
		const auto Geometry = Layout.GeometryOf(*Child);
		Layout.Place(*Child, Geometry, Detail::TRibbonAccess::EditorBounds(*this, *Child, Geometry, Layout.Dpi));
	}
	return true;
}
