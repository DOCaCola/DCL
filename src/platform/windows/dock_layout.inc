namespace Detail
{
	namespace
	{
		std::string DockPath(const TComponent& Root, const TComponent& C)
		{
			if (&Root == &C)
				return {};
			if (!C.GetOwner() || C.GetName().empty())
				throw std::invalid_argument("Dock layouts require named components in the same ownership tree.");
			auto Path = DockPath(Root, *C.GetOwner());
			if (!Path.empty())
				Path += '.';
			Path += C.GetName();
			return Path;
		}

		TControl& DockResolve(TComponent& Root, std::string_view Path)
		{
			auto* C = &Root;
			while (!Path.empty())
			{
				const auto Dot = Path.find('.');
				C = C->FindComponent(Path.substr(0, Dot));
				if (!C || Dot + 1 == Path.size())
					throw std::invalid_argument("Unknown dock component path: " + std::string(Path));
				if (Dot == Path.npos)
					break;
				Path.remove_prefix(Dot + 1);
			}
			if (!C->GetClassIdentity().IsA(TControl::StaticIdentity()))
				throw std::invalid_argument("A dock layout path must refer to a control.");
			return static_cast<TControl&>(*C);
		}
	} // namespace

	void TDockingAccess::CollectDockLayout(const TComponent& Root, const TComponent& Owner, std::vector<TDockLayoutItem>& Out)
	{
		const auto* C = Owner.GetClassIdentity().IsA(TControl::StaticIdentity()) ? static_cast<const TControl*>(&Owner) : nullptr;
		if (const auto* Site = C ? C->WindowControl() : nullptr)
		{
			const auto& Entries = TDockingAccess::State(*Site).Entries;
			const auto* Tabs = Site->DockTabs();
			const auto* Bar = TBandAccess::PositioningBar(Site);
			// A pane with several tools records which of them is shown.
			std::vector<const TControl*> Tabbed;
			if (TDockingAccess::ManagesSite(*Site))
				for (const auto& Pane : DockPanes(Entries))
					if (Pane.Members.size() > 1)
						Tabbed.push_back(PaneActive(Pane.Members, nullptr));
			for (std::size_t I = 0; I < Entries.size(); ++I)
			{
				const auto& E = Entries[I];
				if (!E.Client)
					continue;
				auto& Record = Out.emplace_back();
				Record.Client = DockPath(Root, *E.Client.Get());
				Record.Site = DockPath(Root, *Site);
				if (Bar)
					Record.BandPosition = Bar->GetBandPosition(*E.Client.Get());
				Record.Side = E.Side;
				if (E.Beside && (E.Beside.Get()->GetHostDockSite() == Site || E.Beside.Get() == TDockingAccess::SiteDocument(*Site)))
					Record.Beside = DockPath(Root, *E.Beside.Get());
				Record.Selected = Tabs && Tabs->GetTabIndex() == static_cast<int>(I);
				Record.Active = std::ranges::find(Tabbed, E.Client.Get()) != Tabbed.end();
				Record.AutoHide = TDockingAccess::State(*E.Client.Get()).AutoHide;
				Record.Visible = E.Client.Get()->GetVisible();
				Record.DockSize = TLogicalSize{ E.Client.Get()->GetLRDockWidth(), E.Client.Get()->GetTBDockHeight() };
			}
		}
		if (C)
		{
			auto& S = TDockingAccess::State(*C);
			if (S.Floating && S.Site.Get() == S.Floating.get())
			{
				auto& R = Out.emplace_back();
				R.Client = DockPath(Root, *C);
				R.Floating = std::get<TFormGeometry>(S.Floating->GetGeometry());
				R.Visible = C->GetVisible();
			}
		}
		for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
			CollectDockLayout(Root, Owner.GetComponent(I), Out);
	}
} // namespace Detail

std::string TWinControl::SaveDockLayout() const
{
	if (!IsApplicationReady())
		throw std::logic_error("Saving a dock layout requires a runtime root.");
	std::vector<Detail::TDockLayoutItem> Items;
	Detail::TDockingAccess::CollectDockLayout(*this, *this, Items);
	return Detail::EncodeDockLayout(Items);
}

void TWinControl::RestoreDockLayout(std::string_view Json)
{
	if (!IsApplicationReady())
		throw std::logic_error("Restoring a dock layout requires a runtime root.");
	TDispatchScope Scope(GetContext());
	const auto Items = Detail::DecodeDockLayout(Json);

	struct TPlacement
	{
		TComponentRef<TControl> Client, Beside;
		TComponentRef<TWinControl> Site;
	};

	std::vector<TPlacement> Placements;
	std::unordered_map<TControl*, TWinControl*> Parents;
	for (const auto& I : Items)
	{
		auto* C = &Detail::DockResolve(*this, I.Client);
		auto* Site = I.Floating ? nullptr : Detail::TControlAccess::Window(Detail::DockResolve(*this, I.Site));
		if (C->GetClassIdentity().IsA(TForm::StaticIdentity()) || !Parents.emplace(C, Site).second ||
			(!I.Floating && (!Site || !Site->GetDockSite())))
			throw std::invalid_argument("Invalid client or site in dock layout: " + I.Client);
		if (I.Selected && (!Site || !Site->DockTabs()))
			throw std::invalid_argument("Only a dock tab set supports tab selection.");
		if (I.Active && !Detail::TDockingAccess::ManagesSite(*Site))
			throw std::invalid_argument("Only a managed dock site has active pane tools.");
		if (I.AutoHide != TAlign::None && !Detail::TDockingAccess::Guided(*Site))
			throw std::invalid_argument("Only a managed dock site with pane captions auto-hides tools.");
		if (I.BandPosition && !Detail::TBandAccess::PositioningBar(Site))
			throw std::invalid_argument("A band position requires a control bar.");
		TPlacement P;
		P.Client = TComponentRef<TControl>(*C);
		if (Site)
			P.Site = TComponentRef<TWinControl>(*Site);
		if (!I.Beside.empty())
		{
			auto* Beside = &Detail::DockResolve(*this, I.Beside);
			const bool DocumentArea = Site && Beside == Detail::TDockingAccess::SiteDocument(*Site);
			if (Beside == C || (!DocumentArea && (!Parents.contains(Beside) || Parents.at(Beside) != Site)))
				throw std::invalid_argument("A dock neighbour must already belong to the same site.");
			P.Beside = TComponentRef<TControl>(*Beside);
		}
		Placements.push_back(P);
	}
	for (const auto& [Child, Site] : Parents)
	{
		std::unordered_set<TControl*> Ancestors{ Child };
		for (auto* P = Site; P; P = Parents.contains(P) ? Parents.at(P) : P->AuthoredParent())
			if (!Ancestors.insert(P).second)
				throw std::invalid_argument("Dock layout contains a cycle.");
	}
	std::vector<Detail::TDockLayoutItem> Current;
	Detail::TDockingAccess::CollectDockLayout(*this, *this, Current);
	for (const auto& I : Current)
	{
		auto& C = Detail::DockResolve(*this, I.Client);
		if (!Parents.contains(&C))
			Detail::TDockingAccess::Reset(C);
	}
	for (std::size_t Index = 0; Index < Items.size(); ++Index)
	{
		const auto& P = Placements[Index];
		const auto& I = Items[Index];
		if (!P.Client || (!I.Floating && !P.Site))
			throw std::logic_error("A dock layout component was disposed.");
		auto& C = *P.Client.Get();
		if (I.DockSize)
		{
			C.SetLRDockWidth(I.DockSize->Width);
			C.SetTBDockHeight(I.DockSize->Height);
		}
		const bool Accepted = I.Floating ? C.ManualFloat(*I.Floating) : C.ManualDock(*P.Site.Get(), I.Side, P.Beside.Get());
		if (!Accepted)
			throw std::runtime_error("Dock layout placement refused: " + I.Client);
		if (I.BandPosition)
			static_cast<TControlBar*>(P.Site.Get())->SetBandPosition(C, *I.BandPosition);
		Detail::TDockingAccess::State(C).AutoHide = I.AutoHide;
		C.SetVisible(I.Visible);
		if (auto* Site = C.GetHostDockSite())
			Detail::TDockingAccess::Refresh(*Site);
	}
	for (std::size_t I = 0; I < Items.size(); ++I)
		if (Items[I].Active)
			Detail::TDockingAccess::Activate(*Placements[I].Client.Get());
	for (std::size_t I = 0; I < Items.size(); ++I)
		if (Items[I].Selected)
		{
			const auto& P = Placements[I];
			auto* Strip = P.Site ? P.Site.Get()->DockTabs() : nullptr;
			if (!Strip)
				throw std::logic_error("The dock tab set was disposed during restoration.");
			const auto& E = Detail::TDockingAccess::State(*Strip).Entries;
			const auto It = std::ranges::find_if(E,
				[&](const auto& V)
				{
					return V.Client.Get() == P.Client.Get();
				});
			Strip->SetTabIndex(static_cast<int>(It - E.begin()));
		}
}
