class TNativeTabControlPeer final : public TWinControlAccessiblePeer
{
public:
	explicit TNativeTabControlPeer(TTabControl& Tabs)
		: TWinControlAccessiblePeer(Tabs, TAccessibleRole::Tab, true, false)
		, Tabs_(Tabs)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (Id)
			(void)IndexOf(Id);
		auto Patterns = Id ? TAccessiblePatternSet{ TAccessiblePattern::Legacy } : TWinControlAccessiblePeer::GetPatterns(0);
		if (GetControl(0).GetMode() == TCreationMode::Runtime)
			Patterns.Add(Id ? TAccessiblePattern::SelectionItem : TAccessiblePattern::Selection);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto State = TWinControlAccessiblePeer::ReadState(0);
		auto& Tabs = *Tabs_.Get();
		const auto Window = Tabs.GetHandle();
		const int Focus = Window && State.Focused ? TabCtrl_GetCurFocus(Window) : -1;
		if (!Part)
		{
			State.Focused = State.Focused && Focus < 0;
			const auto Position = Tabs.GetTabPosition();
			State.Orientation = Position == TTabPosition::Left || Position == TTabPosition::Right ? TAccessibleOrientation::Vertical
																								  : TAccessibleOrientation::Horizontal;
			if (Tabs.GetMode() == TCreationMode::Runtime)
			{
				State.SelectionPolicy = { false, Tabs.GetTabIndex() >= 0 };
			}
			return State;
		}
		const auto Index = IndexOf(Part);
		State.Role = TAccessibleRole::TabItem;
		State.Name = AccessibleCaption(Tabs.GetTabs().GetItem(Index));
		State.HelpText.clear();
		State.Selected = Tabs.GetTabIndex() == Index;
		State.Focused = Focus == Index;
		RECT Bounds{};
		if (Window && TabCtrl_GetItemRect(Window, Index, &Bounds))
		{
			MapWindowPoints(Window, nullptr, reinterpret_cast<POINT*>(&Bounds), 2);
			RECT Host{ static_cast<LONG>(State.Bounds.X), static_cast<LONG>(State.Bounds.Y), static_cast<LONG>(State.Bounds.X + State.Bounds.Width),
				static_cast<LONG>(State.Bounds.Y + State.Bounds.Height) };
			IntersectRect(&Bounds, &Bounds, &Host);
		}
		State.Bounds = { double(Bounds.left), double(Bounds.top), double(Bounds.right - Bounds.left), double(Bounds.bottom - Bounds.top) };
		State.Offscreen = State.Offscreen || IsRectEmpty(&Bounds);
		return State;
	}

	TAccessibleLookup FocusedPart(TAccessiblePartId Part) const override
	{
		const auto Window = Tabs_.Get()->GetHandle();
		if (Part || !Window || GetFocus() != Window)
			return { true, {} };
		SyncParts();
		const int Index = TabCtrl_GetCurFocus(Window);
		return { true, TAccessibleReference{ Tabs_, Index < 0 ? 0 : Parts_.at(Index) } };
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		if (Part)
		{
			IndexOf(Part);
			return {};
		}
		SyncParts();
		std::vector<TAccessibleReference> Result;
		for (auto Id : Parts_)
			Result.push_back({ Tabs_, Id });
		auto Content = TWinControlAccessiblePeer::Children(0);
		Result.insert(Result.end(), Content.begin(), Content.end());
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		if (!Part)
			return TWinControlAccessiblePeer::Parent(0);
		IndexOf(Part);
		return TAccessibleReference{ Tabs_, 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		if (Part)
		{
			IndexOf(Part);
			return {};
		}
		SyncParts();
		const int Index = Tabs_.Get()->GetTabIndex();
		if (Index < 0)
			return {};
		return { { Tabs_, Parts_.at(Index) } };
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		if (!Request.Part)
			return TWinControlAccessiblePeer::Execute(Request);
		const auto Index = IndexOf(Request.Part);
		auto& Tabs = *Tabs_.Get();
		if (!Tabs.IsApplicationReady() || !TNativeAccessibilityAccess::InputAllowed(Tabs))
			throw std::logic_error("The tab strip cannot accept input.");
		switch (Request.Operation)
		{
			case TAccessibleOperation::FocusInternal:
				if (::GetFocus() != Tabs.GetHandle())
					throw std::logic_error("The tab strip does not have focus.");
				[[fallthrough]];
			case TAccessibleOperation::Select:
				SelectAccessibleTab(Tabs, Index);
				return;
			case TAccessibleOperation::AddToSelection:
				if (Tabs.GetTabIndex() == Index)
					return;
				if (Tabs.GetTabIndex() < 0)
				{
					SelectAccessibleTab(Tabs, Index);
					return;
				}
				throw std::logic_error("A tab strip selects one tab at a time.");
			case TAccessibleOperation::RemoveFromSelection:
				if (Tabs.GetTabIndex() != Index)
					return;
				throw std::logic_error("The active tab requires a selection.");
			default:
				throw std::invalid_argument("Unsupported tab operation.");
		}
	}

private:
	void SyncParts() const
	{
		const auto& Tabs = Tabs_.Get()->GetTabs();
		if (Tabs == Captions_)
			return;
		// Tab lists have no item objects. Keep the identity of unchanged captions, including duplicate occurrences.
		std::map<std::wstring_view, std::vector<TAccessiblePartId>> Previous;
		for (auto I = Parts_.size(); I > 0; --I)
			Previous[Captions_.GetItem(I - 1)].push_back(Parts_[I - 1]);
		std::vector<TAccessiblePartId> Next;
		Next.reserve(Tabs.GetCount());
		for (const auto& Caption : Tabs.GetValues())
		{
			auto It = Previous.find(Caption);
			if (It != Previous.end() && !It->second.empty())
			{
				Next.push_back(It->second.back());
				It->second.pop_back();
			}
			else
				Next.push_back(TAccessibilityAccess::NewPartId(*Tabs_.Get()));
		}
		Captions_ = Tabs;
		Parts_.swap(Next);
	}

	int IndexOf(TAccessiblePartId Part) const
	{
		SyncParts();
		const auto It = std::ranges::find(Parts_, Part);
		if (It == Parts_.end())
			throw std::out_of_range("The tab is no longer available.");
		return static_cast<int>(It - Parts_.begin());
	}

	TComponentRef<TTabControl> Tabs_;
	mutable TStringList Captions_;
	mutable std::vector<TAccessiblePartId> Parts_;
};
