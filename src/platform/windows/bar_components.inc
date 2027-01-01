void TToolBar::SetActionAvailability(std::function<bool(const TAction&)> Predicate)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto Prepared = Predicate ? std::make_shared<const std::function<bool(const TAction&)>>(std::move(Predicate)) : nullptr;
	auto Plan = Detail::TBarAccess::PrepareChange(*this, true);
	Plan.CheckCurrent();
	ActionAvailability_ = std::move(Prepared);
	Detail::TBarAccess::Changed(*this, Plan);
}

TToolBarButton::TToolBarButton(TConstructionKey Key, TToolBarButtonStyle Kind)
	: TComponent(
		  Key,
		  +[](const TComponent& Owner)
		  {
			  return Owner.GetClassIdentity().IsA(TToolBar::StaticIdentity());
		  })
	, Kind_(Kind)
	, OnClick_(
		  *this,
		  +[](const TComponent& Source)
		  {
			  if (static_cast<const TToolBarButton&>(Source).GetStyle() == TToolBarButtonStyle::Separator)
				  throw std::invalid_argument("A separator has no click binding.");
		  })
{
	switch (Kind)
	{
		case TToolBarButtonStyle::Push:
		case TToolBarButtonStyle::Separator:
		case TToolBarButtonStyle::Check:
		case TToolBarButtonStyle::CheckGroup:
		case TToolBarButtonStyle::DropDown:
			break;
		default:
			throw std::invalid_argument("Unknown toolbar item kind.");
	}
	AccessiblePart_ = Detail::TAccessibilityAccess::NewPartId(*this);
}

TToolBarButton::~TToolBarButton() noexcept = default;

void TToolBarButton::PrepareDisposal() noexcept
{
	Detail::TPopupAccess::ConsumerDisposed(*this);
}

void TToolBarButton::PrepareOwnedComponentAdoption(TComponent&)
{
	throw std::invalid_argument("A toolbar item cannot own components.");
}

TToolBarButtonStyle TToolBarButton::GetStyle() const
{
	GetContext().CheckThread();
	return Kind_;
}

TComponentRef<TAction> TToolBarButton::GetAction() const
{
	GetContext().CheckThread();
	return Action_;
}

void Detail::TBarAccess::ValidateAction(TToolBarButton& Item, TComponentRef<TAction> Value)
{
	if (Item.Kind_ == TToolBarButtonStyle::Separator && Value.GetIdentity())
		throw std::logic_error("A separator has no action.");
	if (Value.GetIdentity())
	{
		auto* Action = Value.Get();
		if (!Action)
			throw std::invalid_argument("Toolbar action expired.");
		Item.CheckRelationship(*Action);
		if (Action->GetMode() != Item.GetMode())
			throw std::invalid_argument("Toolbar action requires the same mode.");
		if (auto* Bar = Owner(Item); Bar && !ValidControlAction(*Bar, *Action))
			throw std::invalid_argument("Toolbar action is outside the current form action list.");
		if (auto* Bar = Owner(Item); Bar && Bar->GetImages() && Action->GetImageIndex() >= 0 &&
			static_cast<std::size_t>(Action->GetImageIndex()) >= Bar->GetImages().Get()->GetCount())
			throw std::out_of_range("Toolbar image index is outside its image list.");
	}
}

void TToolBarButton::SetAction(TComponentRef<TAction> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TBarAccess::ValidateAction(*this, Value);
	if (Action_.GetIdentity() == Value.GetIdentity())
		return;
	if (auto* Bar = Detail::TBarAccess::Owner(*this))
		Detail::TBarAccess::ValidateItems(*Bar, this, Kind_, Checked_, ImageIndex_, Value);
	auto Plan = Detail::TBarAccess::PrepareItemChange(*this, {}, {}, true, true);
	auto Link = Detail::TBarAccess::PrepareActionLink(*this, Value, Detail::TBarAccess::Owner(*this));
	Plan.CheckCurrent();
	if (!Link.Current())
		throw std::logic_error("Toolbar Action link preparation was superseded.");
	Detail::TBarAccess::PublishAction(*this, Value);
	Link.Publish();
	Detail::TBarAccess::ItemChanged(*this, Plan);
}

TComponentRef<TContextMenu> TToolBarButton::GetDropDownMenu() const
{
	GetContext().CheckThread();
	return Popup_;
}

void TToolBarButton::SetDropDownMenu(TComponentRef<TContextMenu> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TPopupAccess::Set(*this, Value);
}

std::uint16_t TToolBarButton::GetNativeCommandId() const
{
	GetContext().CheckThread();
	auto* Bar = Detail::TBarAccess::Owner(*this);
	if (!Bar || !Bar->HandleAllocated() || !Detail::TBarAccess::State(*Bar)->Window)
		return 0;
	for (const auto& E : *Detail::TBarAccess::State(*Bar)->Entries)
		if (E.Item.Get() == this)
			return E.Id;
	return 0;
}

TToolBar::TToolBar(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::ToolBar, TConstructionModes::RuntimeAndDesign)
	, OnHotItemChange_(*this)
{
	Detail::TControlInputAccess::SetClickCapture(*this, Detail::TClickCapture::NativeGesture);
	Detail::TBarAccess::Initialize(*this);
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 34 });
	SetAlign(TAlign::Top);
}

TToolBar::~TToolBar() noexcept = default;

std::uint64_t TToolBar::NativePopupGeneration() const
{
	return Detail::TBarAccess::State(*this)->InputMeaning;
}

bool TToolBar::HasNativePresentationWork() const noexcept
{
	return Images_.GetIdentity() != 0;
}

std::shared_ptr<Detail::TPreparedControlPresentation> TToolBar::PrepareNativePresentation(TDpi Dpi)
{
	struct TPresentation final : Detail::TPreparedControlPresentation
	{
		TComponentRef<TToolBar> Source;
		std::shared_ptr<Detail::TToolbarView> View;
		std::shared_ptr<Detail::TBarState> State;
		TComponentRef<TImageList> Images;
		HWND Window;
		std::uint64_t Generation, Revision;

		TPresentation(TToolBar& C, std::shared_ptr<Detail::TToolbarView> V)
			: Source(C)
			, View(std::move(V))
			, State(Detail::TBarAccess::State(C))
			, Images(C.GetImages())
			, Window(C.GetHandle())
			, Generation(State->Generation)
			, Revision(Images ? Detail::ImageRevision(*Images.Get()) : 0)
		{
		}

		bool IsCurrent() const override
		{
			return View && Source && Source.Get()->GetHandle() == Window && State->Generation == Generation &&
				Source.Get()->GetImages().GetIdentity() == Images.GetIdentity() &&
				(!View->Commands || View->Commands->Revision == View->CommandRevision) &&
				(!Images || Detail::ImageRevision(*Images.Get()) == Revision);
		}

		bool Complete(Detail::TNativePresentationMode Mode) override
		{
			if (!Detail::NativePresentationCurrent(IsCurrent(), Mode, "Toolbar DPI presentation was superseded."))
				return false;
			State->Dirty = true;
			State->Failed = false;
			Detail::TBarAccess::ToolBar(*Source.Get(), Detail::TNativePublicationPurpose::Presentation, Mode);
			return IsCurrent();
		}

		void Abandon() noexcept override
		{
			if (State->PreparedToolbar == View)
				State->PreparedToolbar.reset();
		}

		void FinishSourceChange() override
		{
		}

		Detail::TNativePresentationPhase GetPhase() const noexcept override
		{
			return Detail::TNativePresentationPhase::Toolbar;
		}

		void Publish() noexcept override
		{
			View->ExpectedGeneration = State->Generation;
			Detail::TBarAccess::Carry(*Source.Get(), View);
		}
	};

	auto* Root = Detail::ParentForm(*this);
	const auto Commands = Root && GetMode() == TCreationMode::Runtime ? Detail::TCommandAccess::State(*Root) : nullptr;
	auto View = Detail::TBarAccess::PrepareView(*this, Commands, Detail::TNativePresentationMode::Live, nullptr, Dpi);
	return std::make_shared<TPresentation>(*this, std::move(View));
}

void TToolBar::PrepareOwnedComponentAdoption(TComponent& Component)
{
	if (!Component.GetClassIdentity().IsA(TToolBarButton::StaticIdentity()))
		throw std::invalid_argument("A toolbar owns only toolbar items.");
	auto* Item = static_cast<TToolBarButton*>(&Component);
	Detail::TBarAccess::ValidateItems(
		*this, Item, Item->GetStyle(), Item->GetLocalChecked(), Item->GetLocalImageIndex(), Item->GetAction(), nullptr, -1, false, true);
	auto Plan = std::make_shared<Detail::TPreparedBarChange>(Detail::TBarAccess::PrepareChange(*this, true, true));
	Plan->Members = Detail::TBarAccess::PrepareMembers(*this, nullptr, {}, {}, Item);
	Plan->AdoptionTarget = TComponentRef<TToolBarButton>(*Item);
	if (Item->GetAction().GetIdentity())
		Plan->Links.push_back(Detail::TBarAccess::PrepareActionLink(*Item, Item->GetAction(), this));
	Plan->CheckCurrent();
	PreparedAdoption_ = std::move(Plan);
}

void TToolBar::OwnedComponentAdded(TComponent&) noexcept
{
	auto Plan = std::exchange(PreparedAdoption_, {});
	Detail::TBarAccess::Changed(*this, *Plan);
}

void TToolBar::ValidatePreparedOwnedComponentAdoption(const TComponent& Component) const
{
	if (!PreparedAdoption_ || PreparedAdoption_->AdoptionTarget.Get() != &Component)
		throw std::logic_error("Toolbar adoption preparation was superseded.");
	PreparedAdoption_->CheckCurrent();
}

void TToolBar::PrepareOwnedComponentRemoval(TComponent& Component)
{
	auto Plan = std::make_shared<Detail::TPreparedBarChange>(Detail::TBarAccess::PrepareChange(*this, true, true));
	const std::array Removed{ TComponentRef<TComponent>(Component) };
	Plan->Members = Detail::TBarAccess::PrepareMembers(*this, nullptr, {}, {}, nullptr, Removed);
	for (const auto& Ref : Removed)
		if (auto* Item = static_cast<TToolBarButton*>(Ref.Get()); Item->GetAction().GetIdentity())
			Plan->Links.push_back(Detail::TBarAccess::PrepareActionLink(*Item, {}, nullptr));
	Plan->CheckCurrent();
	PreparedRemoval_ = std::move(Plan);
}

void TToolBar::OwnedComponentRemoved(TComponent& Item) noexcept
{
	auto Plan = std::exchange(PreparedRemoval_, {});
	Detail::TBarAccess::Changed(*this, *Plan);
	if (Detail::TBarAccess::State(*this)->Form)
		if (const auto C = Detail::TCommandAccess::State(*Detail::TBarAccess::State(*this)->Form.Get()))
			C->Ids.Release(Item.GetIdentity());
}

void TToolBar::PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>> Removed)
{
	auto Plan = std::make_shared<Detail::TPreparedBarChange>(Detail::TBarAccess::PrepareChange(*this, true, true));
	Plan->Members = Detail::TBarAccess::PrepareMembers(*this, nullptr, {}, {}, nullptr, Removed);
	for (const auto& Ref : Removed)
		if (auto* Item = static_cast<TToolBarButton*>(Ref.Get()); Item->GetAction().GetIdentity())
			Plan->Links.push_back(Detail::TBarAccess::PrepareActionLink(*Item, {}, nullptr));
	Plan->CheckCurrent();
	PreparedRemoval_ = std::move(Plan);
}

void TToolBar::OwnedComponentsRemoved(std::span<const TComponentRef<TComponent>> Removed) noexcept
{
	auto Plan = std::exchange(PreparedRemoval_, {});
	Detail::TBarAccess::Changed(*this, *Plan);
	if (Detail::TBarAccess::State(*this)->Form)
		if (const auto C = Detail::TCommandAccess::State(*Detail::TBarAccess::State(*this)->Form.Get()))
			for (const auto& R : Removed)
				C->Ids.Release(R.GetIdentity());
}

void TToolBar::ValidatePreparedOwnedComponentRemoval(const TComponent&) const
{
	PreparedRemoval_->CheckCurrent();
}

void TToolBar::ValidatePreparedOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) const
{
	PreparedRemoval_->CheckCurrent();
}

TToolBarButton& TToolBar::AddItem(TToolBarButtonStyle Kind)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	return Create<TToolBarButton>(Kind);
}

std::size_t TToolBar::GetItemCount() const
{
	GetContext().CheckThread();
	return GetComponentCount();
}

TToolBarButton& TToolBar::GetItem(std::size_t Index) const
{
	GetContext().CheckThread();
	return static_cast<TToolBarButton&>(GetComponent(Index));
}

TComponentRef<TImageList> TToolBar::GetImages() const
{
	GetContext().CheckThread();
	return Images_;
}

bool TToolBar::GetShowCaptions() const
{
	GetContext().CheckThread();
	return ShowCaptions_;
}

void TToolBar::SetShowCaptions(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Value == ShowCaptions_)
		return;
	auto Plan = Detail::TBarAccess::PrepareChange(*this, true);
	Plan.CheckCurrent();
	Detail::TBarAccess::PublishShowCaptions(*this, Value);
	Detail::TBarAccess::Changed(*this, Plan);
}

TBarDrawingStyle TToolBar::GetDrawingStyle() const
{
	GetContext().CheckThread();
	return DrawingStyle_;
}

void TToolBar::SetDrawingStyle(TBarDrawingStyle Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::BarDrawingStyle(static_cast<std::int64_t>(Value));
	if (Value == DrawingStyle_)
		return;
	DrawingStyle_ = Value;
	Detail::TBarAccess::DrawingStyleChanged(*this);
}

std::optional<std::size_t> TToolBar::GetHotItem() const
{
	GetContext().CheckThread();
	return Detail::TBarAccess::State(*this)->Hot;
}

TEvent<>& TToolBar::GetOnHotItemChange() noexcept
{
	return OnHotItemChange_;
}

std::optional<TPixelBounds> TToolBar::GetItemRect(std::size_t Index) const
{
	GetContext().CheckThread();
	GetItem(Index);
	if (!HandleAllocated())
		return {};
	RECT Rect{};
	Detail::NativeOperationResult(SendMessageW(GetHandle(), TB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Rect)) != 0, "TB_GETITEMRECT failed.");
	return TPixelBounds{ Rect.left, Rect.top, Rect.right - Rect.left, Rect.bottom - Rect.top };
}

void TToolBar::AutoSize()
{
	TDispatchScope Scope(GetContext());
	CheckRealizationReady();
	if (!HandleAllocated())
		throw std::logic_error("Toolbar is not realized.");
	Detail::TBarAccess::Measure(*this, Detail::TNativePresentationMode::Strict);
}

void TToolBar::Rebuild()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TBarAccess::ReserveAdvance(Detail::TBarAccess::State(*this), 2, false);
	Detail::TBarAccess::State(*this)->Failed = false;
	Detail::TBarAccess::State(*this)->Dirty = true;
	Detail::TDeferredAccess::ProjectCommandView(*this, TDeferredFailureSource::ToolBars,
		[&]
		{
			if (!HandleAllocated())
				Realize();
			else
				Detail::TBarAccess::ToolBar(*this, Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Live);
		});
}

void TStatusBar::ChildDetached(TControl& Child) noexcept
{
	for (std::size_t I = 0; I < Panels_.GetCount(); ++I)
	{
		const auto& Stored = Panels_.GetPanel(I);
		if (Stored.Control.GetIdentity() != Child.GetIdentity())
			continue;
		try
		{
			auto Panel = Stored;
			Panel.Control = {};
			SetPanel(I, Panel);
		}
		catch (...)
		{
			Detail::ReportCommandProjectionFailure(
				ExistingSession(GetContext()), std::current_exception(), Detail::TProjectionContext::Reporting, TDeferredFailureSource::Status);
		}
		break;
	}
}

void TStatusBar::ValidateChildParent(const TControl& Child, TWinControl* Parent) const
{
	if (Parent == this && !Detail::TControlAccess::IsWindowed(Child))
		throw std::invalid_argument("A status bar hosts windowed controls.");
}

TStatusBar::TStatusBar(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::StatusBar, TConstructionModes::RuntimeAndDesign)
	, OnPanelDoubleClick_(*this)
{
	Detail::TBarAccess::Initialize(*this);
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 24 });
	SetAlign(TAlign::Bottom);
}

TStatusBar::~TStatusBar() noexcept = default;

const wchar_t* TStatusBar::NativeCreationText() const
{
	return L"";
}

void TStatusBar::ApplyCaption(const std::wstring&)
{
}

void TStatusBar::ValidateAlign(TAlign Value) const
{
	if (Value != TAlign::None && Value != TAlign::Top && Value != TAlign::Bottom)
		throw std::invalid_argument("Status alignment requires None, Top or Bottom.");
}

bool TStatusBar::GetSizeGrip() const
{
	GetContext().CheckThread();
	return SizeGrip_;
}

void TStatusBar::SetSizeGrip(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (SizeGrip_ == Value)
		return;
	SizeGrip_ = Value;
	Detail::TBarAccess::ProjectGrip(*this);
}

bool TStatusBar::GetSimplePanel() const
{
	GetContext().CheckThread();
	return SimplePanel_;
}

void TStatusBar::SetSimplePanel(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (SimplePanel_ == Value)
		return;
	SimplePanel_ = Value;
	Detail::TBarAccess::ProjectSimple(*this);
}

std::wstring_view TStatusBar::GetSimpleText() const
{
	GetContext().CheckThread();
	return SimpleText_;
}

void TStatusBar::SetSimpleText(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::ValidateStatusBarPanelText(Value);
	if (SimpleText_ == Value)
		return;
	SimpleText_ = Value;
	Detail::TBarAccess::ProjectSimpleText(*this);
}

TStatusBarPanelBevel TStatusBar::GetSimpleBevel() const
{
	GetContext().CheckThread();
	return SimpleBevel_;
}

void TStatusBar::SetSimpleBevel(TStatusBarPanelBevel Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	(void)Detail::TBarAccess::BevelBits(Value);
	if (SimpleBevel_ == Value)
		return;
	SimpleBevel_ = Value;
	Detail::TBarAccess::ProjectSimple(*this);
}

TStatusBarPanelCollection TStatusBar::GetPanels() const
{
	GetContext().CheckThread();
	return Panels_;
}

void TStatusBar::SetPanels(std::span<const TStatusBarPanel> Panels)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::ValidateStatusBarPanelWidths(Panels);
	for (const auto& P : Panels)
		Detail::ValidateStatusBarPanelText(P.Text);
	if (Panels.size() == Panels_.GetCount() && std::equal(Panels.begin(), Panels.end(), Panels_.GetValues().begin()))
		return;
	TStatusBarPanelCollection Candidate(Panels);
	auto Plan = Detail::TBarAccess::PrepareStatusChange(*this, Candidate);
	Plan.CheckCurrent();
	Detail::TBarAccess::PublishStatus(*this, Candidate, Plan);
}

std::size_t TStatusBar::GetPanelCount() const
{
	GetContext().CheckThread();
	return Panels_.GetCount();
}

TStatusBarPanel TStatusBar::GetPanel(std::size_t Index) const
{
	GetContext().CheckThread();
	return Panels_.GetPanel(Index);
}

void TStatusBar::SetPanelText(std::size_t Index, std::wstring_view Text)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto& Current = Panels_.GetPanel(Index);
	if (Current.Text == Text)
		return;
	auto Candidate = Current;
	Candidate.Text = Text;
	SetPanel(Index, Candidate);
}

void TStatusBar::SetPanel(std::size_t Index, const TStatusBarPanel& Panel)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Panels_.GetPanel(Index) == Panel)
		return;
	std::vector<TStatusBarPanel> Candidate(Panels_.GetValues().begin(), Panels_.GetValues().end());
	Candidate[Index] = Panel;
	SetPanels(Candidate);
}

void TStatusBar::SetPanelKind(std::size_t Index, TStatusBarPanelKind Kind)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto& Current = Panels_.GetPanel(Index);
	if (Current.Kind == Kind)
		return;
	auto Candidate = Current;
	Candidate.Kind = Kind;
	SetPanel(Index, Candidate);
}

void TStatusBar::SetPanelWidth(std::size_t Index, int Width)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const auto& Current = Panels_.GetPanel(Index);
	if (Current.Width == Width)
		return;
	auto Candidate = Current;
	Candidate.Width = Width;
	SetPanel(Index, Candidate);
}

std::optional<TPixelBounds> TStatusBar::GetPanelRect(std::size_t Index) const
{
	GetContext().CheckThread();
	if (Index >= Panels_.GetCount())
		throw std::out_of_range("Status panel index is unavailable.");
	if (SimplePanel_ || !HandleAllocated())
		return {};
	const auto Read = Detail::TStatusAccessibilityAccess::Capture(const_cast<TStatusBar&>(*this));
	return Detail::TStatusAccessibilityAccess::PanelRect(Read, Index);
}

std::optional<std::size_t> TStatusBar::GetClickedPanel() const
{
	GetContext().CheckThread();
	return Detail::TBarAccess::State(*this)->Clicked;
}

TEvent<>& TStatusBar::GetOnPanelDoubleClick() noexcept
{
	return OnPanelDoubleClick_;
}

void TStatusBar::AutoSize()
{
	TDispatchScope Scope(GetContext());
	CheckRealizationReady();
	if (!HandleAllocated())
		throw std::logic_error("Status bar is not realized.");
	int TallestIcon = 0;
	for (const auto& Icon : Detail::TBarAccess::State(*this)->StatusIcons)
		if (Icon)
			TallestIcon = std::max(TallestIcon, Icon->Height);
	Detail::TBarAccess::Measure(*this, TallestIcon, true);
}

void TStatusBar::Rebuild()
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TBarAccess::State(*this)->Failed = false;
	Detail::TBarAccess::State(*this)->Dirty = true;
	Detail::TDeferredAccess::ProjectCommandView(*this, TDeferredFailureSource::Status,
		[&]
		{
			if (!HandleAllocated())
				Realize();
			else
				Detail::TBarAccess::Status(*this);
		});
}

namespace Detail
{
	constexpr std::array<std::string_view, 6> ToolbarMembers{ "Style", "Caption", "Hint", "ImageIndex", "Enabled", "Checked" };

	TToolBarButtonStyle PersistedToolbarKind(std::int64_t V)
	{
		if (V < 0 || V > 4)
			throw std::out_of_range("Persisted toolbar kind is unknown.");
		return static_cast<TToolBarButtonStyle>(V);
	}

	void ValidateToolbarPresentation(std::span<const TPropertyValue> V)
	{
		const auto K = PersistedToolbarKind(std::get<std::int64_t>(V[0]));
		TCommandAccess::Text(std::get<std::wstring>(V[1]), true);
		TCommandAccess::Text(std::get<std::wstring>(V[2]), false);
		const auto I = std::get<std::int64_t>(V[3]);
		if (I < -1 || I > INT_MAX)
			throw std::out_of_range("Toolbar image index is invalid.");
		if (K == TToolBarButtonStyle::Separator &&
			(!std::get<std::wstring>(V[1]).empty() || !std::get<std::wstring>(V[2]).empty() || I != -1 || !std::get<bool>(V[4]) ||
				std::get<bool>(V[5])))
			throw std::invalid_argument("A separator requires default local presentation.");
	}

	void ValidateLinkedControlGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto A = N.GetReference("Action", "ToolbarGraph");
		if (!A)
			return;
		const auto& Action = G.Find(*A);
		G.CheckRule(
			[&]
			{
				if (!Action.Owner || !G.Find(*Action.Owner).RequireClass("LinkedActionOwner").IsA(TActionList::StaticIdentity()))
					throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, "Action", "Action requires an Action List owner.");
			});
		if (!G.Root)
			return;
		const auto* Root = MenuGraphForm(N, G);
		if (Root && Root->GetReference("ActionList", "ToolbarGraph") == Action.Owner)
			return;
		if (!FrameActionInGraph(Action, G.Find(*G.Root), G))
			throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, "Action",
				"Linked controls require the configured form action list or an action list in a hosted frame.");
	}

	void ValidateToolbarItemGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		G.CheckRule(
			[&]
			{
				ValidateLinkedControlGraph(N, G);
			});
		G.CheckRule(
			[&]
			{
				ValidatePopupConsumerGraph(N, G, "DropDownMenu", N.Owner ? &G.Find(*N.Owner) : nullptr);
			});
		if (N.GetReference("DropDownMenu", "ToolbarGraph") &&
			PersistedToolbarKind(std::get<std::int64_t>(N.GetValue("Style", "ToolbarGraph"))) != TToolBarButtonStyle::DropDown)
			throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, "DropDownMenu", "Only DropDown accepts a menu.");
		if (PersistedToolbarKind(std::get<std::int64_t>(N.GetValue("Style", "ToolbarGraph"))) == TToolBarButtonStyle::Separator)
		{
			if (N.GetReference("Action", "ToolbarGraph"))
				throw TComponentGraphError(TComponentGraphErrorKind::Reference, N.Id, "Action", "A separator has no Action.");
			if (!N.Events.empty())
				throw TComponentGraphError(TComponentGraphErrorKind::Event, N.Id, "OnClick", "A separator has no click binding.");
		}
	}

	void ValidateToolbarChildren(std::span<const TOwnedComponentValues> Children, const TComponentGraphView& Graph)
	{
		for (const auto& C : Children)
		{
			if (!C.IsClassAvailable())
			{
				Graph.Defer(C, "ToolbarComposition");
				continue;
			}
			if (&C.RequireClass("ToolbarComposition").GetIdentity() != &TToolBarButton::StaticIdentity())
				throw std::invalid_argument("Toolbars own only exact toolbar items.");
		}
	}

	void ValidateToolbarGraph(const TComponentGraphNode& N, const TComponentGraphView& G)
	{
		const auto Source = N.GetReference("Images", "ToolbarGraph");
		std::optional<std::size_t> Count;
		if (Source)
		{
			const auto& Images = G.Find(*Source);
			if (Images.IsClassAvailable())
				Count = std::get<TImageCollection>(Images.GetValue("Images", "ToolbarGraph")).GetCount();
			else
				G.Defer(Images, "ToolbarImageIndex");
		}
		bool Group = false;
		for (const auto Id : N.Children)
		{
			const auto& Item = G.Find(Id);
			if (!Item.IsClassAvailable())
			{
				G.Defer(Item, "ToolbarCheckGroup");
				Group = false;
				continue;
			}
			const auto K = PersistedToolbarKind(std::get<std::int64_t>(Item.GetValue("Style", "ToolbarGraph")));
			auto I = std::get<std::int64_t>(Item.GetValue("ImageIndex", "ToolbarGraph"));
			std::optional<bool> Checked = std::get<bool>(Item.GetValue("Checked", "ToolbarGraph"));
			const auto CheckIndex = [&](std::int64_t Index)
			{
				if (Count && Index >= 0 && static_cast<std::size_t>(Index) >= *Count)
					throw TComponentGraphError(
						TComponentGraphErrorKind::Property, Item.Id, "ImageIndex", "Toolbar image index requires an existing explicit source slot.");
			};
			CheckIndex(I);
			if (const auto A = Item.GetReference("Action", "ToolbarGraph"))
			{
				const auto& Action = G.Find(*A);
				if (Action.IsClassAvailable())
				{
					I = std::get<std::int64_t>(Action.GetValue("ImageIndex", "ToolbarGraph"));
					Checked = std::get<bool>(Action.GetValue("Checked", "ToolbarGraph"));
					CheckIndex(I);
				}
				else
				{
					G.Defer(Action, "ToolbarEffectiveAction");
					Checked.reset();
				}
			}
			if (K != TToolBarButtonStyle::CheckGroup)
				Group = false;
			else if (Checked && *Checked)
			{
				if (Group)
					throw TComponentGraphError(TComponentGraphErrorKind::Property, Item.Id, "Checked",
						"Only one effectively checked item is allowed in a contiguous group.");
				Group = true;
			}
		}
	}
}

const Dcl::TClassIdentity& TToolBarButton::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TToolBarButton", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			return Traits;
		}());
	return Identity;
}

void TCompiledFormWrites::ToolbarPresentation(TToolBarButton& Control, std::int64_t Style, const std::wstring& Caption, const std::wstring& Hint,
	std::int64_t ImageIndex, bool Enabled, bool Checked)
{
	Control.SetLocalPresentation(Detail::PersistedToolbarKind(Style), Caption, Hint, static_cast<int>(ImageIndex), Enabled, Checked);
}

const TClassDescriptor& TToolBarButton::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"Push" }, TPropertyChoice{ std::int64_t{ 1 }, L"Separator" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Check" }, TPropertyChoice{ std::int64_t{ 3 }, L"CheckGroup" },
			TPropertyChoice{ std::int64_t{ 4 }, L"DropDown" } };
		const std::array Properties{ TPropertyDescriptor(
										 "DropDownMenu", TValueKind::ComponentReference,
										 [](const TComponent& C) -> TPropertyValue
										 {
											 return TComponentRef<TComponent>(Detail::DescriptorReceiver<TToolBarButton>(C).GetDropDownMenu());
										 },
										 [](TComponent& C, const TPropertyValue& V)
										 {
											 const auto& R = std::get<TComponentRef<TComponent>>(V);
											 auto* P = static_cast<TContextMenu*>(R.Get());
											 Detail::DescriptorReceiver<TToolBarButton>(C).SetDropDownMenu(
												 P ? TComponentRef<TContextMenu>(*P) : TComponentRef<TContextMenu>{});
										 },
										 &TContextMenu::StaticIdentity(), P, nullptr, nullptr,
										 [](TComponent& C)
										 {
											 (void)Detail::DescriptorReceiver<TToolBarButton>(C);
										 },
										 L"Popup for the dropdown arrow; none leaves main-click execution available.", {},
										 TReferenceLoadPhase::References, nullptr, Detail::TPopupAccess::PrepareToolbar)
										 .WithCompiledWrite(TCompiledFormWrite::Setter)
										 .WithCategory(TPropertyCategory::Behavior),

			TPropertyDescriptor(
				"Style", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TToolBarButton>(C).GetStyle());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TToolBarButton>(C).SetStyle(Detail::PersistedToolbarKind(std::get<std::int64_t>(V)));
				},
				nullptr, P,
				[](const TPropertyValue& V)
				{
					(void)Detail::PersistedToolbarKind(std::get<std::int64_t>(V));
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TToolBarButton>(C);
				},
				L"Push, Separator, Check, CheckGroup or DropDown; clear conflicting local values and bindings explicitly.", Choices)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TToolBarButton, std::wstring, &TToolBarButton::GetLocalCaption, &TToolBarButton::SetLocalCaption>(
				"Caption", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::TCommandAccess::Text(std::get<std::wstring>(V), true);
				},
				L"Stored local caption; a linked Action supplies the displayed caption.")
				.WithCompiledRead("GetLocalCaption")
				.WithCategory(TPropertyCategory::Appearance)
				.WithTextLines(TTextLines::Single),
			MakeProperty<TToolBarButton, std::wstring, &TToolBarButton::GetLocalHint, &TToolBarButton::SetLocalHint>(
				"Hint", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::TCommandAccess::Text(std::get<std::wstring>(V), false);
				},
				L"Stored local hint; a linked Action supplies the displayed hint.")
				.WithCompiledRead("GetLocalHint")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TToolBarButton, std::int64_t, &TToolBarButton::GetLocalImageIndex, &TToolBarButton::SetLocalImageIndex>(
				"ImageIndex", nullptr, P,
				[](const TPropertyValue& V)
				{
					const auto I = std::get<std::int64_t>(V);
					if (I < -1 || I > INT_MAX)
						throw std::out_of_range("Toolbar image index is invalid.");
				},
				L"Local slot in Toolbar.Images, retained while bound. An Action supplies an index; the toolbar's explicit list supplies the image.")
				.WithCompiledRead("GetLocalImageIndex")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ImageIndex)),
			MakeProperty<TToolBarButton, bool, &TToolBarButton::GetLocalEnabled, &TToolBarButton::SetLocalEnabled>(
				"Enabled", nullptr, P, nullptr, L"Stored local availability; a linked Action supplies effective availability.")
				.WithCompiledRead("GetLocalEnabled")
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TToolBarButton, bool, &TToolBarButton::GetLocalChecked, &TToolBarButton::SetLocalChecked>(
				"Checked", nullptr, P, nullptr, L"Stored local checked state; a linked Action supplies effective checked state.")
				.WithCompiledRead("GetLocalChecked")
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Action", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TToolBarButton>(C).GetAction());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto& R = std::get<TComponentRef<TComponent>>(V);
					auto* A = static_cast<TAction*>(R.Get());
					Detail::DescriptorReceiver<TToolBarButton>(C).SetAction(A ? TComponentRef<TAction>(*A) : TComponentRef<TAction>{});
				},
				&TAction::StaticIdentity(), P, nullptr, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TToolBarButton>(C);
				},
				L"An Action overrides local presentation and execution. Clearing it reveals exact stored locals and OnClick.", {},
				TReferenceLoadPhase::References, nullptr, Detail::TBarAccess::PrepareActionWrite)
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Action) };
		const std::array Events{ MakeEvent<TToolBarButton, &TToolBarButton::GetOnClick>(
			"OnClick", L"After an enabled item invokes its local command without an Action binding. Sender is the toolbar item.")
				.WithCategory(TPropertyCategory::Action) };
		const std::array<TPropertyAssignment, 8> Defaults{ { { "Style", std::int64_t{ 0 } }, { "Caption", std::wstring(L"") },
			{ "Hint", std::wstring(L"") }, { "ImageIndex", std::int64_t{ -1 } }, { "Enabled", true }, { "Checked", false },
			{ "Action", TComponentRef<TComponent>{} }, { "DropDownMenu", TComponentRef<TComponent>{} } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"ToolbarPresentation", Detail::ToolbarMembers, &Detail::ValidateToolbarPresentation,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				TCompiledFormWrites::ToolbarPresentation(Detail::DescriptorReceiver<TToolBarButton>(C), std::get<std::int64_t>(V[0]),
					std::get<std::wstring>(V[1]), std::get<std::wstring>(V[2]), std::get<std::int64_t>(V[3]), std::get<bool>(V[4]),
					std::get<bool>(V[5]));
			},
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TToolBarButton>(C);
			},
			nullptr, TPropertyGroupLoadPhase::BeforeOwnership, Detail::TBarAccess::PrepareItemWrite) };

		return TClassDescriptor(
			StaticIdentity(), &TComponent::StaticClass(), Detail::AccessibilityProperties<TToolBarButton>(Properties),
			std::vector(Events.begin(), Events.end()), Dcl::TClassConstruction::Concrete, Detail::AccessibilityDefaults(Defaults),
			Detail::AccessibilityGroups<TToolBarButton>(Groups), TVisualCapabilities{},
			[](const TClassDescriptor& Owner)
			{
				if (&Owner.GetIdentity() != &TToolBar::StaticIdentity())
					throw std::invalid_argument("Toolbar items require an exact toolbar owner.");
			},
			[](std::span<const TOwnedComponentValues> Children, const TComponentGraphView&)
			{
				if (!Children.empty())
					throw std::invalid_argument("Toolbar items are leaves.");
			},
			&Detail::ValidateToolbarItemGraph);
	}();
	return Type;
}

const TClassIdentity& TToolBarButton::GetClassIdentity() const
{
	return StaticIdentity();
}

const Dcl::TClassIdentity& TToolBar::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TToolBar", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = Detail::OrdinaryLayout;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 34 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TToolBar::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array DrawingStyles{ TPropertyChoice{ std::int64_t{ 0 }, L"Normal" }, TPropertyChoice{ std::int64_t{ 1 }, L"Flat" } };
		const std::array OwnProperties{ MakeProperty<TToolBar, bool, &TToolBar::GetShowCaptions, &TToolBar::SetShowCaptions>("ShowCaptions", nullptr,
											P, nullptr, L"Display effective item captions beside their images.", {},
											Detail::TBarAccess::PrepareShowCaptionsWrite)
											.WithCompiledWrite(TCompiledFormWrite::Setter)
											.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"DrawingStyle", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TToolBar>(C).GetDrawingStyle());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TToolBar>(C).SetDrawingStyle(Detail::BarDrawingStyle(V));
				},
				nullptr, P,
				[](const TPropertyValue& V)
				{
					(void)Detail::BarDrawingStyle(V);
				},
				nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TToolBar>(C);
				},
				L"How the bar and its buttons are painted: the system look, or flat in the dock colors.", DrawingStyles,
				TReferenceLoadPhase::References, nullptr, Detail::TBarAccess::PrepareDrawingStyleWrite)
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"Images", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TToolBar>(C).GetImages());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto& R = std::get<TComponentRef<TComponent>>(V);
					auto* I = static_cast<TImageList*>(R.Get());
					Detail::DescriptorReceiver<TToolBar>(C).SetImages(I ? TComponentRef<TImageList>(*I) : TComponentRef<TImageList>{});
				},
				&TImageList::StaticIdentity(), P, nullptr, nullptr,
				[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TToolBar>(C);
				},
				L"Explicit image source for local and Action-linked items. ActionList.Images can contain different assets at the same index.", {},
				TReferenceLoadPhase::References, nullptr, Detail::TBarAccess::PrepareImagesWrite)
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Appearance) };
		const std::array Events{ MakeEvent<TToolBar, &TToolBar::GetOnHotItemChange>(
			"OnHotItemChange", L"After the native hot item changes or the pointer leaves. Read GetHotItem; an empty index means no hot item.")
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array<TPropertyAssignment, 4> OwnDefaults{ { { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 34 } } },
			{ "ShowCaptions", false }, { "DrawingStyle", std::int64_t{ 0 } }, { "Images", TComponentRef<TComponent>{} } } };
		const auto Properties = Detail::WithLayoutProperties<63>(OwnProperties);
		const auto Defaults = Detail::WithLayoutDefaults<63>(OwnDefaults, TAlign::Top);

		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			Detail::ControlInputEvents<TToolBar,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter | Detail::InputExit>(Events),
			Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), {}, TVisualCapabilities{ true, false, false }, nullptr,
			&Detail::ValidateToolbarChildren, &Detail::ValidateToolbarGraph, {}, Detail::OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TToolBar::GetClassIdentity() const
{
	return StaticIdentity();
}

const Dcl::TClassIdentity& TStatusBar::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TStatusBar", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, true, false, false, false };
			Traits.Layout = { 7, true, true, true, true };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 24 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave;
			return Traits;
		}());
	return Identity;
}

void TCompiledFormWrites::Panels(TStatusBar& Bar, const TStatusBarPanelCollection& Values)
{
	Bar.SetPanels(Values.GetValues());
}

const TClassDescriptor& TStatusBar::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		constexpr auto P = TPropertyRole::PersistentValue;
		const std::array Bevels{ TPropertyChoice{ 0LL, L"Lowered" }, TPropertyChoice{ 1LL, L"None" }, TPropertyChoice{ 2LL, L"Raised" } };
		const std::array OwnProperties{
            MakeProperty<TStatusBar, bool, &TStatusBar::GetSizeGrip, &TStatusBar::SetSizeGrip>(
                "SizeGrip", nullptr, P, nullptr, L"Show a resize grip in the bottom-right corner of a sizable form.", {}, [](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite> {
                    auto& Bar = Detail::DescriptorReceiver<TStatusBar>(O);
                    return std::make_unique<Detail::TPreparedStoredField<bool, &Detail::TBarAccess::ProjectGrip>>(
                        Bar, Bar.SizeGrip_, std::get<bool>(V.front()));
                }).WithCategory(TPropertyCategory::Appearance),
            MakeProperty<TStatusBar, bool, &TStatusBar::GetSimplePanel, &TStatusBar::SetSimplePanel>(
                "SimplePanel", nullptr, P, nullptr, L"Show a single text area across the status bar.", {}, [](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite> {
                    auto& Bar = Detail::DescriptorReceiver<TStatusBar>(O);
                    return std::make_unique<Detail::TPreparedStoredField<bool, &Detail::TBarAccess::ProjectSimple>>(
                        Bar, Bar.SimplePanel_, std::get<bool>(V.front()));
                }).WithCategory(TPropertyCategory::Appearance),
            MakeProperty<TStatusBar, std::wstring, &TStatusBar::GetSimpleText, &TStatusBar::SetSimpleText>(
                "SimpleText", nullptr, P, [](const TPropertyValue& V) { Detail::ValidateStatusBarPanelText(std::get<std::wstring>(V)); }, L"Text displayed in simple mode.", {}, [](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite> {
                    auto& Bar = Detail::DescriptorReceiver<TStatusBar>(O);
                    return std::make_unique<Detail::TPreparedStoredField<std::wstring, &Detail::TBarAccess::ProjectSimpleText>>(
                        Bar, Bar.SimpleText_, std::get<std::wstring>(V.front()));
                }).WithCategory(TPropertyCategory::Appearance),
            TPropertyDescriptor("SimpleBevel", TValueKind::Integer,
                [](const TComponent& C) -> TPropertyValue { return static_cast<std::int64_t>(Detail::DescriptorReceiver<TStatusBar>(C).GetSimpleBevel()); },
                [](TComponent& C, const TPropertyValue& V) { Detail::DescriptorReceiver<TStatusBar>(C).SetSimpleBevel(static_cast<TStatusBarPanelBevel>(std::get<std::int64_t>(V))); },
                nullptr, P, [](const TPropertyValue& V) { (void)Detail::TBarAccess::BevelBits(static_cast<TStatusBarPanelBevel>(std::get<std::int64_t>(V))); }, nullptr,
                [](TComponent& C) { (void)Detail::DescriptorReceiver<TStatusBar>(C); }, L"Border around the text in simple mode.", Bevels, TReferenceLoadPhase::References, nullptr,
                [](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite> {
                    auto& Bar = Detail::DescriptorReceiver<TStatusBar>(O);
                    return std::make_unique<Detail::TPreparedStoredField<TStatusBarPanelBevel, &Detail::TBarAccess::ProjectSimple>>(
                        Bar, Bar.SimpleBevel_, static_cast<TStatusBarPanelBevel>(std::get<std::int64_t>(V.front())));
                }).WithCategory(TPropertyCategory::Appearance),
            TPropertyDescriptor("Panels",TValueKind::StatusBarPanelCollection,
                [](const TComponent& C)->TPropertyValue{return Detail::DescriptorReceiver<TStatusBar>(C).GetPanels();},
                [](TComponent& C,const TPropertyValue& V){Detail::DescriptorReceiver<TStatusBar>(C).SetPanels(std::get<TStatusBarPanelCollection>(V).GetValues());},nullptr,P,nullptr,nullptr,
                [](TComponent& C){(void)Detail::DescriptorReceiver<TStatusBar>(C);},L"The panels of the status bar. Only the last panel can stretch to fill the remaining width.",{},
                TReferenceLoadPhase::References,nullptr,Detail::TBarAccess::PrepareStatusWrite).WithCompiledWrite(TCompiledFormWrite::Operation).WithCategory(TPropertyCategory::Data).WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StatusBarPanels))};
		const std::array Events{ MakeEvent<TStatusBar, &TStatusBar::GetOnPanelDoubleClick>(
			"OnPanelDoubleClick", L"When an enabled panel is double-clicked. Read GetClickedPanel for its zero-based index.")
				.WithCategory(TPropertyCategory::Action) };
		const std::array<TPropertyAssignment, 6> OwnDefaults{ { { "SizeGrip", true }, { "SimplePanel", false }, { "SimpleText", std::wstring{} },
			{ "SimpleBevel", std::int64_t{ 0 } }, { "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 24 } } },
			{ "Panels", TStatusBarPanelCollection{} } } };
		const std::array<std::string_view, 1> Withheld{ "Caption" };
		const auto Properties = Detail::WithLayoutProperties<7>(OwnProperties);
		const auto Defaults = Detail::WithLayoutDefaults<7>(OwnDefaults, TAlign::Bottom);

		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::vector(Properties.begin(), Properties.end()),
			Detail::ControlInputEvents<TStatusBar,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseDown | Detail::InputMouseUp | Detail::InputMouseMove |
					Detail::InputMouseEnter | Detail::InputMouseLeave>(Events),
			Dcl::TClassConstruction::Concrete, std::vector(Defaults.begin(), Defaults.end()), {}, TVisualCapabilities{ true, true, false }, nullptr,
			nullptr, nullptr, Withheld, TLayoutCapabilities{ 7, true, true, true, true });
	}();
	return Type;
}

const TClassIdentity& TStatusBar::GetClassIdentity() const
{
	return StaticIdentity();
}

bool TToolBar::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

bool TStatusBar::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}
