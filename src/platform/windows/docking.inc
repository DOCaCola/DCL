Detail::TDockSitePolicy TWinControl::DockSitePolicy() const
{
	return { .Managed = GetUseDockManager() };
}

Detail::TDockSitePolicy TControlBar::DockSitePolicy() const
{
	return { .AcceptsClients = GetAutoDock() };
}

Detail::TDockSitePolicy TFloatingDockSite::DockSitePolicy() const
{
	return { .Managed = GetUseDockManager(), .Floating = true };
}

Detail::TDockSitePolicy TDockTabSet::DockSitePolicy() const
{
	return {};
}

TWinControl* TControl::GetHostDockSite() const
{
	GetContext().CheckThread();
	return Docking_->Placement ? Docking_->Placement->Site.Get() : nullptr;
}

TWinControl* TControl::AuthoredParent() const
{
	return Docking_->Placement && Docking_->Placement->Site.GetIdentity() ? Docking_->Placement->OriginalParent.Get() : Parent_;
}

std::vector<TComponentRef<TWinControl>> Detail::TDockingAccess::AuthoredTabList(const TWinControl& Parent)
{
	std::vector<TComponentRef<TWinControl>> Order;
	for (const auto& Ref : State(Parent).OriginalTabOrder)
		if (Ref && Ref.Get()->AuthoredParent() == &Parent)
			Order.push_back(Ref);
	for (auto* Child : Parent.NativeState_->TabList)
	{
		if (Child->AuthoredParent() != &Parent)
			continue;
		const TComponentRef<TWinControl> Ref(*Child);
		if (State(Parent).OriginalTabOrder.empty() ||
			std::ranges::none_of(Order,
				[&](const auto& Entry)
				{
					return Entry.Get() == Child;
				}))
			Order.push_back(Ref);
	}
	return Order;
}

TPropertyValue TControl::CaptureDockProperty(const TPropertyDescriptor& Property) const
{
	if (auto* Dock = Detail::TDockProjection::Get(*this))
		return Dock->Capture(*this, Property);
	return Property.Get(*this);
}

std::vector<TControl*> TControl::AuthoredChildren() const
{
	const auto& C = static_cast<const TWinControl&>(*this);
	if (auto* Dock = Detail::TDockProjection::Get(C))
		return Dock->Children(C);
	std::vector<TControl*> Children;
	for (std::size_t I = 0; I < C.GetControlCount(); ++I)
		Children.push_back(&C.GetControl(I));
	return Children;
}

TPropertyValue Detail::TDockingAccess::Capture(const TControl& C, const TPropertyDescriptor& Property) const
{
	if (Property.GetName() == "TabOrder")
	{
		const auto* Container = C.AuthoredParent();
		if (!Container)
			return std::int64_t{ -1 };
		if (!State(*Container).OriginalTabOrder.empty() || !State(*Container).Entries.empty())
		{
			const auto Order = Detail::TDockingAccess::AuthoredTabList(*Container);
			return std::int64_t(std::ranges::find_if(Order,
									[&](const auto& Ref)
									{
										return Ref.Get() == &C;
									}) -
				Order.begin());
		}
	}
	for (const auto& Field : State(C).OriginalProperties)
		if (Field.Name == Property.GetName())
			return Field.Value;
	if (State(C).OriginalTabs)
	{
		if (Property.GetName() == "Tabs")
			return *State(C).OriginalTabs;
		if (Property.GetName() == "TabIndex")
			return std::int64_t{ State(C).OriginalTabIndex };
	}
	return Property.Get(C);
}

std::vector<TControl*> Detail::TDockingAccess::Children(const TWinControl& C) const
{
	std::vector<TControl*> Children;
	for (const auto& Ref : State(C).OriginalOrder)
		if (Ref && Ref.Get()->AuthoredParent() == &C)
			Children.push_back(Ref.Get());
	const auto& Container = C;
	for (std::size_t I = 0; I < Container.GetControlCount(); ++I)
	{
		auto& Child = Container.GetControl(I);
		if (Child.AuthoredParent() == &C && (State(C).OriginalOrder.empty() || std::ranges::find(Children, &Child) == Children.end()))
			Children.push_back(&Child);
	}
	return Children;
}

namespace Detail
{
	namespace
	{
		// The anchor of a pane opened beside the site's document area.
		constexpr int DockDocumentPane = -2;

		// A pane groups the entries that share one area of a managed site. An entry
		// docked to the client side of an existing pane joins it as a tab; any other
		// entry opens a new pane that splits its neighbour's pane, or the whole site
		// when it has no neighbour. A neighbour that is no tool of the site is the
		// site's document area.
		struct TDockPaneMembers
		{
			std::vector<TControl*> Members;
			int Anchor = -1;
			TAlign Side = TAlign::Client;
		};

		std::vector<TDockPaneMembers> DockPanes(const std::vector<TDockEntry>& Entries)
		{
			std::vector<TDockPaneMembers> Panes;
			std::unordered_map<const TControl*, int> PaneOf;
			for (const auto& E : Entries)
			{
				auto* Client = E.Client.Get();
				if (!Client)
					continue;
				const auto Found = E.Beside ? PaneOf.find(E.Beside.Get()) : PaneOf.end();
				int Anchor = -1;
				if (Found != PaneOf.end())
					Anchor = Found->second;
				else if (E.Beside)
					Anchor = DockDocumentPane;
				if (E.Side == TAlign::Client && !Panes.empty())
				{
					const int Pane = Anchor >= 0 ? Anchor : static_cast<int>(Panes.size()) - 1;
					Panes[Pane].Members.push_back(Client);
					PaneOf[Client] = Pane;
					continue;
				}
				auto& Pane = Panes.emplace_back();
				Pane.Members.push_back(Client);
				Pane.Anchor = Anchor;
				Pane.Side = E.Side;
				PaneOf[Client] = static_cast<int>(Panes.size()) - 1;
			}
			return Panes;
		}

		bool ToolVisible(const TControl& Tool)
		{
			return Tool.GetVisible() && TDockingAccess::State(Tool).AutoHide == TAlign::None;
		}

		// A client drop without a neighbour joins the most recently opened pane.
		TControl* JoinedPane(const std::vector<TDockEntry>& Entries)
		{
			const auto Panes = DockPanes(Entries);
			return Panes.empty() ? nullptr : Panes.back().Members.front();
		}

		// The pane shows its most recently activated visible tool.
		TControl* PaneActive(const std::vector<TControl*>& Members, const TControl* Forced)
		{
			TControl* Active = nullptr;
			for (auto* Tool : Members)
			{
				if (Tool == Forced)
					return Tool;
				if (ToolVisible(*Tool) && (!Active || TDockingAccess::State(*Tool).Activation > TDockingAccess::State(*Active).Activation))
					Active = Tool;
			}
			return Active;
		}
	} // namespace

	bool TDockingAccess::ManagesSite(const TWinControl& Site)
	{
		return Site.DockSitePolicy().Managed;
	}

	bool TDockingAccess::Guided(const TWinControl& Site)
	{
		const auto Policy = Site.DockSitePolicy();
		return Policy.Managed && !Policy.Floating;
	}

	// The document area of a managed site is its visible client-aligned child that
	// is not docked. The tool panes split the site around it; it has no pane chrome
	// and holds no tools.
	TControl* TDockingAccess::SiteDocument(const TWinControl& Site)
	{
		if (!ManagesSite(Site))
			return nullptr;
		for (std::size_t I = 0; I < Site.GetControlCount(); ++I)
		{
			auto& Child = Site.GetControl(I);
			if (Child.GetAlign() == TAlign::Client && Child.GetVisible() && Child.GetHostDockSite() != &Site)
				return &Child;
		}
		return nullptr;
	}

	TControl* TDockingAccess::ActiveTool(const TWinControl& Site, const TControl& Tool)
	{
		for (const auto& Pane : DockPanes(State(Site).Entries))
			if (std::ranges::find(Pane.Members, &Tool) != Pane.Members.end())
				return PaneActive(Pane.Members, nullptr);
		return nullptr;
	}

	void TDockingAccess::Refresh(TWinControl& Site)
	{
		auto& S = State(Site);
		// A slide ends when its tool is closed, pinned again or leaves the site.
		if (auto* Tool = S.Slid.Get(); Tool && (Tool->GetHostDockSite() != &Site || !Tool->GetVisible() || State(*Tool).AutoHide == TAlign::None))
			S.Slid = {};
		if (!S.Slid)
		{
			S.SlideSticky = false;
			if (S.SlideFrame && !DestroyWindow(std::exchange(S.SlideFrame, nullptr)))
				NativeError("Destroy dock slide frame");
			if (Site.Session_ && Site.Session_->DockSlideSite.Get() == &Site)
				Site.Session_->DockSlideSite = {};
		}
		const auto Entries = State(Site).Entries;
		for (const auto& Entry : Entries)
			if (auto* Client = Entry.Client.Get())
				Client->ApplyVisible(Client->GetVisible());
		Site.Realign();
		if (Site.GetHandle())
			InvalidateRect(Site.GetHandle(), nullptr, TRUE);
	}

	void TDockingAccess::Activate(TControl& Tool)
	{
		auto* Site = State(Tool).Site.Get();
		if (!Site)
			return;
		State(Tool).Activation = ++State(*Site).ActivationClock;
		Refresh(*Site);
	}

	void TDockingAccess::RemoveEntry(TWinControl& Site, std::vector<TDockEntry>& Entries, const TControl& Tool)
	{
		const auto Moving = std::ranges::find_if(Entries,
			[&](const auto& E)
			{
				return E.Client.GetIdentity() == Tool.GetIdentity();
			});
		if (Moving == Entries.end())
			return;
		TControl* Heir = nullptr;
		if (ManagesSite(Site))
			for (const auto& Pane : DockPanes(Entries))
				if (Pane.Members.size() > 1 && Pane.Members.front() == &Tool)
					Heir = Pane.Members[1];
		if (!Heir)
		{
			for (auto& E : Entries)
				if (E.Beside.GetIdentity() == Tool.GetIdentity())
					E.Beside = Moving->Beside;
			Entries.erase(Moving);
			return;
		}
		// The next tab of the pane takes over the pane's place in the layout.
		const auto Index = Moving - Entries.begin();
		const auto HeirEntry = std::ranges::find_if(Entries,
			[&](const auto& E)
			{
				return E.Client.Get() == Heir;
			});
		TDockEntry Replacement{ HeirEntry->Client, Moving->Beside, Moving->Side };
		Entries.erase(HeirEntry);
		Entries[Index] = Replacement;
		for (auto& E : Entries)
			if (E.Beside.GetIdentity() == Tool.GetIdentity())
				E.Beside = Replacement.Client;
	}

	void TDockingAccess::Tabs(TWinControl& Site)
	{
		auto* Strip = Site.DockTabs();
		if (!Strip)
		{
			// Pane captions and tabs show the tools' captions.
			if (ManagesSite(Site) && Site.GetHandle())
				InvalidateRect(Site.GetHandle(), nullptr, TRUE);
			return;
		}
		auto& S = State(Site);
		if (S.Entries.empty())
		{
			if (S.OriginalTabs)
			{
				Strip->SetTabs(*S.OriginalTabs);
				Strip->SetTabIndex(S.OriginalTabIndex);
				S.OriginalTabs.reset();
			}
			return;
		}
		if (!S.OriginalTabs)
		{
			S.OriginalTabs = Strip->GetTabs();
			S.OriginalTabIndex = Strip->GetTabIndex();
		}
		std::vector<std::wstring_view> Captions;
		for (const auto& Entry : S.Entries)
			if (Entry.Client)
				Captions.push_back(Entry.Client.Get()->GetCaption());
		Strip->SetTabs(TStringList(Captions));
		for (const auto& Entry : S.Entries)
			if (auto* C = Entry.Client.Get())
				C->ApplyVisible(C->GetVisible());
	}

	void TDockingAccess::SelectTab(TWinControl& Site) const
	{
		const auto& Entries = State(std::as_const(Site)).Entries;
		if (Entries.empty())
			return;
		for (const auto& E : Entries)
			if (E.Client)
				E.Client.Get()->ApplyVisible(E.Client.Get()->GetVisible());
		Site.Realign();
	}

	bool TDockingAccess::ShowsControl(const TControl& C)
	{
		auto* Site = C.GetHostDockSite();
		if (Site && ManagesSite(*Site))
		{
			if (State(C).AutoHide != TAlign::None)
				return State(*Site).Slid.Get() == &C;
			return ActiveTool(*Site, C) == &C;
		}
		auto* Strip = Site ? Site->DockTabs() : nullptr;
		if (!Strip)
			return true;
		const auto& Entries = State(*Strip).Entries;
		const auto Index = Strip->GetTabIndex();
		return Index >= 0 && static_cast<std::size_t>(Index) < Entries.size() && Entries[Index].Client.Get() == &C;
	}

	// A docked or floating tool follows its Visible property. Showing a docked tool
	// makes it the shown tool of its pane; a floating tool's window shows and hides
	// with it.
	void TDockingAccess::VisibleChanged(TControl& C) const
	{
		auto& S = State(C);
		const bool Visible = C.GetVisible();
		if (Visible && S.Site)
			S.Activation = ++State(*S.Site.Get()).ActivationClock;
		if (S.Floating)
		{
			const auto Owner = S.Floating->GetWindowOwnerReference();
			if (!Visible || (Owner && IsWindowVisible(Owner.Get()->GetHandle())))
				S.Floating->Show(Visible ? SW_SHOWNOACTIVATE : SW_HIDE);
		}
		if (S.Site)
			Refresh(*S.Site.Get());
	}

	// Controls draw some of their parts in the tool-window look while they are
	// docked, so a dock state change repaints the client with its frames.
	void TDockingAccess::RedrawDockClient(TControl& C)
	{
		auto* Window = C.WindowControl();
		if (Window && Window->HandleAllocated())
			RedrawWindow(Window->GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ERASE | RDW_ALLCHILDREN);
	}

	void TDockingAccess::Reset(TControl& C)
	{
		auto& S = State(C);
		auto Original = S.OriginalParent;
		auto Properties = std::move(S.OriginalProperties);
		Leave(C);
		C.SetParentCore(Original.Get(), TControl::TParentRelation::Ordinary);
		S.Floating.reset();
		if (Original)
		{
			Original.Get()->RestoreChildPlacement(C, Properties);
			Original.Get()->Realign();
		}
		if (Original)
		{
			const auto Order = Original.Get()->AuthoredChildren();
			if (std::ranges::none_of(Order,
					[](const auto* Client)
					{
						return Client->GetHostDockSite();
					}))
			{
				std::vector<TComponentRef<TControl>> Reordered;
				for (auto* Child : Order)
					if (Child->GetParent() == Original.Get())
						Reordered.emplace_back(*Child);
				if (Reordered.size() == Original.Get()->GetControlCount())
					Original.Get()->ReorderControls(Reordered);
				const auto Tabs = AuthoredTabList(*Original.Get());
				for (std::size_t Index = 0; Index < Tabs.size(); ++Index)
					Tabs[Index].Get()->SetTabOrder(Index);
				State(*Original.Get()).OriginalTabOrder.clear();
				State(*Original.Get()).OriginalOrder.clear();
			}
		}
		C.ApplyVisible(C.GetVisible());
		RedrawDockClient(C);
	}

	void TDockingAccess::Leave(TControl& C)
	{
		auto& S = State(C);
		if (auto* Site = S.Site.Get())
		{
			RemoveEntry(*Site, State(*Site).Entries, C);
			S.Site = {};
			S.AutoHide = TAlign::None;
			Tabs(*Site);
			Refresh(*Site);
		}
	}

	void TDockingAccess::Disposing(TControl& C) const noexcept
	{
		try
		{
			if (auto Session = ExistingSession(C.GetContext()); Session && Session->Drag && Session->Drag->Source.GetIdentity() == C.GetIdentity())
			{
				const auto Capture = Session->Drag->Capture;
				Session->Drag.reset();
				if (Capture && GetCapture() == Capture)
					ReleaseCapture();
			}
			if (!C.Docking_->Placement)
				return;
			auto& S = State(C);
			Leave(C);
			for (const auto& Entry : S.Entries)
			{
				if (auto* Client = Entry.Client.Get())
				{
					auto& D = State(*Client);
					D.Site = {};
					Client->SetParentCore(D.OriginalParent.Get(), TControl::TParentRelation::Ordinary);
				}
			}
			S.Entries.clear();
		}
		catch (...)
		{
			if (auto Session = ExistingSession(C.GetContext()))
				Session->ReportFatal(std::current_exception());
		}
	}

	bool TDockingAccess::Dock(TControl& C, TWinControl& Site, TAlign Side, TControl* Beside, bool Floating, TDragObject* Gesture)
	{
		if (!C.IsApplicationReady() || !Site.IsApplicationReady() || C.GetClassIdentity().IsA(TForm::StaticIdentity()))
			throw std::invalid_argument("Docking requires a runtime child control and a runtime site.");
		C.CheckRelationship(Site);
		if (!Accepts(Site, Floating))
			return false;
		// A tool docks beside another tool of the site or beside the site's
		// document area, never into the document area.
		const auto* DocumentArea = SiteDocument(Site);
		const bool Neighbour = !Beside || (Beside != &C && (Beside->GetHostDockSite() == &Site || Beside == DocumentArea));
		if (Side <= TAlign::None || Side > TAlign::Client || !Neighbour || (Side == TAlign::Client && Beside && Beside == DocumentArea))
			throw std::invalid_argument("Invalid docking position.");
		if (Side == TAlign::Client && !Beside && DocumentArea)
		{
			auto Others = State(Site).Entries;
			RemoveEntry(Site, Others, C);
			if (!JoinedPane(Others))
				throw std::invalid_argument("A tool cannot dock into the document area of a site.");
		}
		for (auto* P = &Site; P; P = P->GetParent())
			if (P == &C)
				throw std::invalid_argument("Docking would create a cycle.");
		auto& S = State(C);
		if (S.Moving)
			return false;
		TDispatchScope Scope(C.GetContext());
		const TComponentRef<TControl> Client(C);
		const TComponentRef<TWinControl> Target(Site);
		const auto Old = S.Site;
		S.Moving = true;

		struct TFinish
		{
			bool& Flag;

			~TFinish()
			{
				Flag = false;
			}
		} Finish{ S.Moving };

		if (Old)
		{
			TUnDockArgs Args{ C, Floating ? nullptr : &Site };
			ApplicationCallback(
				[&]
				{
					Old.Get()->GetOnUnDock().Invoke(Args);
				});
			if (!Args.Allow || !Client || !Target || Old.Get() != S.Site.Get())
				return false;
		}
		else
		{
			S.OriginalParent = C.Parent_ ? TComponentRef<TWinControl>(*C.Parent_) : TComponentRef<TWinControl>{};
			S.OriginalProperties.clear();
			if (auto* Parent = C.Parent_)
			{
				State(*Parent).OriginalTabOrder = AuthoredTabList(*Parent);
				auto& Order = State(*Parent).OriginalOrder;
				const auto Children = Parent->AuthoredChildren();
				Order.assign(Children.size(), {});
				for (std::size_t I = 0; I < Children.size(); ++I)
					Order[I] = TComponentRef<TControl>(*Children[I]);
				S.OriginalProperties = Parent->SaveChildPlacement(C);
			}
		}
		auto& Entries = State(Site).Entries;
		Entries.reserve(Entries.size() + 1);
		// A tool leaving its floating host for a site keeps its floating size for the next float.
		if (!Floating && S.Floating && Old.Get() == S.Floating.get())
		{
			const auto Size = PresentedSize(C);
			TDockingState::PropertiesOf(C).UndockWidth = Size.Width;
			TDockingState::PropertiesOf(C).UndockHeight = Size.Height;
		}
		// Reparenting and changing both site lists publish one layout change.
		Site.BeginLayoutUpdate();

		struct TLayoutBatch
		{
			TComponentRef<TWinControl> Target;
			bool Active = true;

			void Finish()
			{
				Active = false;
				if (Target)
					Target.Get()->EndLayoutUpdate();
			}

			~TLayoutBatch() noexcept
			{
				if (!Active || !Target)
					return;
				try
				{
					Finish();
				}
				catch (...)
				{
					ExistingSession(Target.Get()->GetContext())->Report(std::current_exception());
				}
			}
		} Batch{ Target };

		C.SetParentCore(&Site, TControl::TParentRelation::Dock);
		if (!Client || !Target || C.GetParent() != &Site)
			return false;
		Leave(C);
		S.Site = Target;
		if (!Beside && Side == TAlign::Client && ManagesSite(Site))
			Beside = JoinedPane(Entries);
		Entries.push_back({ Client, Beside ? TComponentRef<TControl>(*Beside) : TComponentRef<TControl>{}, Side });
		S.Activation = ++State(Site).ActivationClock;
		if (!Floating)
			S.Floating.reset();
		Tabs(Site);
		if (auto* Strip = Site.DockTabs())
			Strip->SetTabIndex(static_cast<int>(Entries.size() - 1));
		if (!Client || !Target)
			return false;
		Site.Realign();
		Batch.Finish();
		if (Site.GetHandle())
			InvalidateRect(Site.GetHandle(), nullptr, TRUE);
		RedrawDockClient(C);
		TDragObject Object{ C, &Site };
		auto& Drop = Gesture ? *Gesture : Object;
		Drop.Target = &Site;
		Drop.DockSide = Side;
		Refresh(Site);
		if (Client && Target)
			ApplicationCallback(
				[&]
				{
					Site.GetOnDockDrop().Invoke(Drop);
				});
		return true;
	}
} // namespace Detail

bool TControl::ManualDock(TWinControl& Target, TAlign Side, TControl* Beside)
{
	Detail::TDockingAccess::Projection().Install(GetContext());
	return Detail::TDockingAccess::Dock(*this, Target, Side, Beside);
}

bool TControl::ManualFloat(TFormGeometry Bounds)
{
	TDispatchScope Scope(GetContext());
	if (!IsApplicationReady() || GetClassIdentity().IsA(TForm::StaticIdentity()))
		throw std::invalid_argument("Only runtime child controls can float.");
	auto* OwnerForm = AuthoredParent();
	while (OwnerForm && !OwnerForm->GetClassIdentity().IsA(TForm::StaticIdentity()))
		OwnerForm = OwnerForm->AuthoredParent();
	if (!OwnerForm)
		throw std::invalid_argument("A floating client requires an owning form.");
	auto Host = MakeComponent<TFloatingDockSite>(TConstructionContext(GetContext()));
	Host->SetWindowOwner(TComponentRef<TForm>(static_cast<TForm&>(*OwnerForm)));
	Host->SetBorderStyle(TFormBorderStyle::SizeToolWindow);
	Host->SetGeometry(Bounds);
	Host->SetCaption(GetCaption());
	Host->SetDockSite(true);
	Host->SetUseDockManager(true);
	Host->Visible = false;
	Detail::TDockingAccess::State(*Host).FloatingClient = TComponentRef<TControl>(*this);
	Host->Realize();
	if (!Detail::TDockingAccess::Dock(*this, *Host, TAlign::Client, nullptr, true))
		return false;
	Detail::TDockingAccess::State(*this).Floating = std::move(Host);
	if (GetVisible() && OwnerForm->GetHandle() && IsWindowVisible(OwnerForm->GetHandle()))
		Detail::TDockingAccess::State(*this).Floating->Show(SW_SHOWNOACTIVATE);
	return true;
}

TPixelSize TFloatingDockSite::GetContentMinimumPixelSize() const
{
	const auto* Client = Detail::TDockingAccess::State(*this).FloatingClient.Get();
	if (!Client)
		return {};
	const auto Minimum = Detail::TLayoutAccess::OuterMinimum(*Client);
	return { Minimum.cx, Minimum.cy };
}

namespace Detail
{
	void TDockingAccess::ParentChanged(TControl& C) const
	{
		Leave(C);
		auto& S = State(C);
		S.OriginalProperties.clear();
		S.OriginalParent = {};
		S.Floating.reset();
		C.ApplyVisible(C.GetVisible());
	}

	bool TDockingAccess::HideFloatingClient(TForm& Form) const
	{
		auto* Client = State(std::as_const(Form)).FloatingClient.Get();
		if (!Client)
			return false;
		Client->SetVisible(false);
		return true;
	}

	void TDockingAccess::CaptionChanged(TControl& C) const
	{
		const auto& S = TDockingAccess::State(std::as_const(C));
		if (S.Floating)
			S.Floating->SetCaption(C.GetCaption());
		if (S.Site)
			TDockingAccess::Tabs(*S.Site.Get());
	}

	void TDockingAccess::Arrange(
		TWinControl& C, RECT Area, TDpi Dpi, std::vector<TControl*>& Children, const std::function<void(TControl&, RECT)>& Place) const
	{
		if (C.GetUseDockManager())
		{
			auto& S = TDockingAccess::State(C);
			S.LayoutArea = Area;
			S.Panes.clear();
		}
		if (State(std::as_const(C)).Entries.empty() || (!ManagesSite(C) && !C.DockTabs()))
			return;
		const auto* DocumentArea = TDockingAccess::SiteDocument(C);
		std::erase_if(Children,
			[&](auto* Child)
			{
				return Child->GetHostDockSite() == &C || Child == DocumentArea;
			});
		TDockingAccess::Tiles(C, Area, Dpi, Place);
	}

	const TDockProjection& TDockingAccess::Projection()
	{
		static const TDockingAccess Projection;
		return Projection;
	}
}

void TFormComponentSet::EnableDocking()
{
	Docking_ = &Detail::TDockingAccess::Projection();
}
