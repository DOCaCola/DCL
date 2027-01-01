struct TActionBarParts
{
	TComponentRef<TCustomActionBar> List;

	explicit TActionBarParts(TCustomActionBar& Bar)
		: List(Bar)
	{
	}

	std::vector<TActionClientItem*> Entries() const
	{
		return List ? TActionBandUI::DisplayedItems(*List.Get()) : std::vector<TActionClientItem*>{};
	}

	TActionClientItem* Hit(POINT P) const
	{
		for (auto* Item : Entries())
		{
			const auto R = Bounds(*Item);
			if (PtInRect(&R, P))
				return Item;
		}
		return nullptr;
	}

	TActionClientItem* Find(TAccessiblePartId Id) const
	{
		for (auto* Item : Entries())
			if (Item->GetIdentity() == Id)
				return Item;
		return nullptr;
	}

	TActionClientItem& Require(TAccessiblePartId Id) const
	{
		if (auto* I = Find(Id))
			return *I;
		throw std::out_of_range("Action client unavailable.");
	}

	RECT Bounds(const TActionClientItem& I) const
	{
		return List.Get()->GetItemRect(I);
	}

	TAccessibleReference Ref(TActionClientItem& I) const
	{
		return { List, I.GetIdentity() };
	}
};

class TActionBarPeer : public TWinControlAccessiblePeer
{
	std::shared_ptr<TActionBarParts> Parts;

public:
	explicit TActionBarPeer(TCustomActionBar& C)
		: TWinControlAccessiblePeer(C, TAccessibleRole::ToolBar, true, false)
		, Parts(std::make_shared<TActionBarParts>(C))
	{
		TNativeAccessibleSourceConfiguration Config;
		Config.Owner = Parts->List;
		Config.Adapter = std::make_shared<TOwnedPartAdapter<TActionBarParts>>(Parts);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Config);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (!Id)
			return TWinControlAccessiblePeer::GetPatterns(0);
		const auto& Item = Parts->Require(Id);
		if (Item.GetSeparator())
			return { TAccessiblePattern::Legacy };
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy, TAccessiblePattern::Invoke };
		if (Item.GetComponentCount())
			Patterns.Add(TAccessiblePattern::ExpandCollapse);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
	{
		auto S = TWinControlAccessiblePeer::ReadState(0);
		auto& Bar = *Parts->List.Get();
		const bool Popup = TActionBandUI::IsPopup(Bar), Menu = Bar.GetClassIdentity().IsA(TActionMainMenuBar::StaticIdentity());
		if (!Id)
		{
			S.Role = Popup ? TAccessibleRole::Menu : Menu ? TAccessibleRole::MenuBar : TAccessibleRole::ToolBar;
			return S;
		}
		auto& Item = Parts->Require(Id);
		S.Role = Menu || Popup ? TAccessibleRole::MenuItem : TAccessibleRole::Button;
		S.Enabled = S.Enabled && (TActionBandUI::IsExpander(Bar, Item) || Item.CanExecute());
		S.Focused = Bar.GetHotItem() == &Item && (S.Focused || TActionBandUI::IsMenuMode(Bar));
		S.HasPopup = Item.GetComponentCount() > 0;
		if (S.HasPopup)
		{
			S.Expand = TActionBandUI::Expanded(Item) ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
		}
		S.Name.clear();
		auto Caption = Item.EffectiveCaption();
		for (std::size_t I = 0; I < Caption.size(); ++I)
		{
			if (Caption[I] == L'&' && I + 1 < Caption.size())
			{
				if (Caption[++I] != L'&')
					S.AccessKey = std::wstring(L"Alt+") + Caption[I];
			}
			S.Name += Caption[I];
		}
		auto R = Parts->Bounds(Item);
		RECT Client{}, Clipped{};
		GetClientRect(Bar.GetHandle(), &Client);
		S.Offscreen = S.Offscreen || !IntersectRect(&Clipped, &R, &Client);
		S.Bounds = {};
		if (!S.Offscreen)
		{
			MapWindowPoints(Bar.GetHandle(), nullptr, reinterpret_cast<POINT*>(&Clipped), 2);
			S.Bounds = { double(Clipped.left), double(Clipped.top), double(Clipped.right - Clipped.left), double(Clipped.bottom - Clipped.top) };
		}
		if (Item.GetSeparator())
		{
			S.Role = TAccessibleRole::Separator;
			S.Name.clear();
		}
		return S;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
	{
		if (!Id)
			return TWinControlAccessiblePeer::Parent(0);
		Parts->Require(Id);
		return TAccessibleReference{ Parts->List, 0 };
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			Parts->Require(Id);
			return {};
		}
		std::vector<TAccessibleReference> R;
		for (auto* I : Parts->Entries())
			R.push_back(Parts->Ref(*I));
		return R;
	}

	void Execute(const TAccessibleRequest& R) override
	{
		if (R.Part)
		{
			auto& I = Parts->Require(R.Part);
			if (R.Operation == TAccessibleOperation::Collapse)
			{
				TActionBandUI::Collapse(I);
				return;
			}
			if (R.Operation == TAccessibleOperation::Expand && TActionBandUI::Expanded(I))
				return;
			if (R.Operation == TAccessibleOperation::Invoke || R.Operation == TAccessibleOperation::Expand)
			{
				TActionBandUI::Activate(*Parts->List.Get(), I);
				return;
			}
			if (R.Operation == TAccessibleOperation::FocusInternal)
			{
				TActionBandUI::Focus(*Parts->List.Get(), I);
				return;
			}
		}
		TWinControlAccessiblePeer::Execute(R);
	}
};

class TRibbonGroupPeer final : public TActionBarPeer
{
	TRibbonGroup& Group() const
	{
		return static_cast<TRibbonGroup&>(GetControl(0));
	}

public:
	using TActionBarPeer::TActionBarPeer;

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TActionBarPeer::GetPatterns(Id);
		if (!Id && Group().GetCollapsed())
			Patterns.Add(TAccessiblePattern::ExpandCollapse);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
	{
		auto S = TActionBarPeer::ReadState(Id);
		if (!Id)
		{
			auto& G = Group();
			S.Name = G.GetCaption();
			if (G.GetCollapsed())
			{
				S.Role = TAccessibleRole::Button;
				S.HasPopup = true;
				S.Expand = G.GetDroppedDown() ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
			}
		}
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
	{
		auto Items = TActionBarPeer::Children(Id);
		if (!Id && (!Group().GetCollapsed() || Group().GetDroppedDown()))
		{
			const auto Editors = TWinControlAccessiblePeer::Children(0);
			Items.insert(Items.end(), Editors.begin(), Editors.end());
		}
		return Items;
	}

	void Execute(const TAccessibleRequest& R) override
	{
		if (!R.Part && Group().GetCollapsed() && (R.Operation == TAccessibleOperation::Expand || R.Operation == TAccessibleOperation::Collapse))
		{
			Group().SetDroppedDown(R.Operation == TAccessibleOperation::Expand);
			return;
		}
		TActionBarPeer::Execute(R);
	}
};
