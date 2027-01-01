TToolBar& NativeToolbarOwner(const TComponentRef<TToolBar>& Owner)
{
	auto* Bar = Owner.Get();
	if (!Bar)
		throw std::out_of_range("The accessible toolbar is unavailable.");
	return *Bar;
}

TToolBar& NativeToolbarItemOwner(const TComponentRef<TToolBarButton>& Owner)
{
	auto* Item = Owner.Get();
	if (!Item)
		throw std::out_of_range("The accessible toolbar item is unavailable.");
	auto* OwnerComponent = Item->GetOwner();
	if (!OwnerComponent || !OwnerComponent->GetClassIdentity().IsA(TToolBar::StaticIdentity()))
		throw std::out_of_range("The accessible toolbar item is detached.");
	return static_cast<TToolBar&>(*OwnerComponent);
}

void CheckNativeToolbarRead(const TToolbarAccessibleRead& Read)
{
	if (!TToolbarAccessibilityAccess::Current(Read))
		throw std::out_of_range("The accessible toolbar view was superseded.");
}

std::size_t NativeToolbarIndex(const TToolbarAccessibleRead& Read, TComponentId Id)
{
	const auto Found = std::find_if(Read.Members->Items.begin(), Read.Members->Items.end(),
		[&](const auto& Item)
		{
			return Item.Item.GetIdentity() == Id;
		});
	if (Found == Read.Members->Items.end())
		throw std::out_of_range("The accessible toolbar item is unavailable.");
	return static_cast<std::size_t>(Found - Read.Members->Items.begin());
}

const TToolbarAccessibleMembers::TGroup& NativeToolbarGroup(const TToolbarAccessibleRead& Read, TAccessiblePartId Part)
{
	const auto Found = std::find_if(Read.Members->Groups.begin(), Read.Members->Groups.end(),
		[&](const auto& Group)
		{
			return Group.Part == Part;
		});
	if (Found == Read.Members->Groups.end())
		throw std::out_of_range("The accessible toolbar group is unavailable.");
	return *Found;
}

class TNativeToolbarSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TNativeToolbarSourceAdapter(TToolBar& Bar, std::shared_ptr<const TToolbarAccessibleItemIdentity> Identity = {})
		: TNativeAccessibleSourceAdapter(true)
		, Owner_(Bar)
		, Identity_(std::move(Identity))
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& Source) const override
	{
		auto* Bar = Owner_.Get();
		if (!Bar || Source.Input.Get() != Bar || !TNativeAccessibleSourceAdapter::Current(Source))
			return false;
		const auto Read = TToolbarAccessibilityAccess::Capture(*Bar);
		if (!TToolbarAccessibilityAccess::Current(Read))
			return false;
		if (Source.Owner.Get() == Bar)
		{
			return !Source.RootPart ||
				std::find(Read.Members->GroupParts.begin(), Read.Members->GroupParts.end(), Source.RootPart) != Read.Members->GroupParts.end();
		}
		const auto Found = std::find_if(Read.Members->Items.begin(), Read.Members->Items.end(),
			[&](const auto& Item)
			{
				return Item.Item.GetIdentity() == Source.Owner.GetIdentity();
			});
		return Found != Read.Members->Items.end() && Found->Part == Source.NativePart && Found->Identity == Identity_;
	}

	TComponent& InputOwner(const TNativeAccessiblePresentationSource&) const override
	{
		return NativeToolbarOwner(Owner_);
	}

	TNativeAccessiblePresentationReference Resolve(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		auto& Bar = NativeToolbarOwner(Owner_);
		const auto Read = TToolbarAccessibilityAccess::Capture(Bar);
		CheckNativeToolbarRead(Read);
		const auto Root = Source.FragmentRootSource();
		if (!Root || !Root->Current())
			throw std::out_of_range("The accessible toolbar root is unavailable.");
		if (Reference.Owner.Get() == &Bar)
		{
			if (!Reference.Part)
				return { Root, 0 };
			const auto Found = std::find(Read.Members->GroupParts.begin(), Read.Members->GroupParts.end(), Reference.Part);
			if (Found == Read.Members->GroupParts.end())
				return { Root, Reference.Part };
			return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, Reference.Part, Root->Adapter), Reference.Part };
		}
		const auto Found = std::find_if(Read.Members->Items.begin(), Read.Members->Items.end(),
			[&](const auto& Item)
			{
				return Item.Item.GetIdentity() == Reference.Owner.GetIdentity();
			});
		if (Found == Read.Members->Items.end())
			return TNativeAccessibleSourceAdapter::Resolve(Source, Reference);
		auto Adapter = Found->Identity->Adapter.lock();
		if (!Adapter)
		{
			Adapter = std::make_shared<const TNativeToolbarSourceAdapter>(Bar, Found->Identity);
			Found->Identity->Adapter = Adapter;
		}
		return { TNativeAccessibilityAccess::ChildSource(*Root, { Reference.Owner, 0 }, Found->Part, std::move(Adapter)), Reference.Part };
	}

	TAccessibleOperation SelectionOperation(TAccessibleOperation Operation) const override
	{
		if (Identity_ && Operation == TAccessibleOperation::RemoveFromSelection)
			throw std::logic_error("A toolbar group selection cannot be cleared.");
		return Operation == TAccessibleOperation::AddToSelection ? TAccessibleOperation::Select : Operation;
	}

	bool FocusAllowed(const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
	{
		const auto Read = TToolbarAccessibilityAccess::Capture(NativeToolbarOwner(Owner_));
		CheckNativeToolbarRead(Read);
		if (Read.TrackBusy || Source.Owner.Get() == Owner_.Get() && Part)
			return false;
		return TNativeAccessibleSourceAdapter::FocusAllowed(Source, Part);
	}

	std::optional<TNativeAccessiblePresentationReference> FocusTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
	{
		if (Source.Owner.Get() != Owner_.Get())
			return {};
		const auto Read = TToolbarAccessibilityAccess::Capture(NativeToolbarOwner(Owner_));
		CheckNativeToolbarRead(Read);
		if (Read.MenuLoop || !Read.Window || ::GetFocus() != Read.Window)
			return {};
		const auto Hot = TToolbarAccessibilityAccess::Hot(Read);
		if (!Hot)
			return {};
		const auto& Item = Read.Members->Items[*Hot];
		if (Part && Item.Group != Part)
			return {};
		return Resolve(Source, { Item.Item, 0 });
	}

	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const override
	{
		if (Source.Owner.Get() != Owner_.Get())
			return TNativeAccessibleSourceAdapter::HitTarget(Source, Part, X, Y);
		const auto Read = TToolbarAccessibilityAccess::Capture(NativeToolbarOwner(Owner_));
		CheckNativeToolbarRead(Read);
		if (!Read.Window || X < LONG_MIN || X > LONG_MAX || Y < LONG_MIN || Y > LONG_MAX)
			return {};
		const auto Hit = TToolbarAccessibilityAccess::Hit(Read, { static_cast<LONG>(X), static_cast<LONG>(Y) });
		if (Hit && (!Part || Read.Members->Items[*Hit].Group == Part))
			return Resolve(Source, { Read.Members->Items[*Hit].Item, 0 });
		return TNativeAccessiblePresentationReference{ Source.FragmentRootSource(), 0 };
	}

	void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
	{
		if (Request.Part || Source.Owner.Get() == Owner_.Get())
			return;
		const auto Read = TToolbarAccessibilityAccess::Capture(NativeToolbarOwner(Owner_));
		CheckNativeToolbarRead(Read);
		const auto Index = NativeToolbarIndex(Read, Source.Owner.GetIdentity());
		if (Request.Operation == TAccessibleOperation::RemoveFromSelection)
			throw std::logic_error("A toolbar group selection cannot be cleared.");
		if (Request.Operation == TAccessibleOperation::Expand)
		{
			const auto Item = TToolbarAccessibilityAccess::Item(Read, Index);
			if (Item.TrackBusy && !Item.Expanded)
				throw std::logic_error("Another native menu track owns input.");
		}
	}

private:
	TComponentRef<TToolBar> Owner_;
	const std::shared_ptr<const TToolbarAccessibleItemIdentity> Identity_;
};

TAccessibleBounds NativeToolbarBounds(const TToolbarAccessibleRead& Read, std::size_t Index, const TAccessibleBounds& Host)
{
	const auto B = TToolbarAccessibilityAccess::Bounds(Read, Index);
	const RECT Item{ B.Left, B.Top, B.Left + B.Width, B.Top + B.Height };
	const RECT Clip{ static_cast<LONG>(Host.X), static_cast<LONG>(Host.Y), static_cast<LONG>(Host.X + Host.Width),
		static_cast<LONG>(Host.Y + Host.Height) };
	RECT Visible{};
	IntersectRect(&Visible, &Item, &Clip);
	CheckNativeToolbarRead(Read);
	return { static_cast<double>(Visible.left), static_cast<double>(Visible.top), static_cast<double>(Visible.right) - Visible.left,
		static_cast<double>(Visible.bottom) - Visible.top };
}

class TNativeToolbarItemPeer final : public TAccessiblePeer
{
public:
	explicit TNativeToolbarItemPeer(TToolBarButton& Item)
		: TAccessiblePeer(Item)
		, Owner_(Item)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		RequirePart(Id);
		auto& Bar = NativeToolbarItemOwner(Owner_);
		const auto View = TToolbarAccessibilityAccess::Capture(Bar);
		CheckNativeToolbarRead(View);
		const auto Index = NativeToolbarIndex(View, Owner_.GetIdentity());
		if (Bar.GetMode() != TCreationMode::Runtime)
			return { TAccessiblePattern::Legacy };
		switch (View.Members->Items[Index].Kind)
		{
			case TToolBarButtonStyle::Push:
				return { TAccessiblePattern::Legacy, TAccessiblePattern::Invoke };
			case TToolBarButtonStyle::Check:
				return { TAccessiblePattern::Legacy, TAccessiblePattern::Toggle };
			case TToolBarButtonStyle::CheckGroup:
				return { TAccessiblePattern::Legacy, TAccessiblePattern::SelectionItem };
			case TToolBarButtonStyle::DropDown:
				if (TToolbarAccessibilityAccess::Item(View, Index).HasPopup)
					return { TAccessiblePattern::Legacy, TAccessiblePattern::Invoke, TAccessiblePattern::ExpandCollapse };
				return { TAccessiblePattern::Legacy, TAccessiblePattern::Invoke };
			default:
				return { TAccessiblePattern::Legacy };
		}
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		auto& Bar = NativeToolbarItemOwner(Owner_);
		const auto Read = TToolbarAccessibilityAccess::Capture(Bar);
		CheckNativeToolbarRead(Read);
		const auto Index = NativeToolbarIndex(Read, Owner_.GetIdentity());
		const auto Item = TToolbarAccessibilityAccess::Item(Read, Index);
		const auto Kind = Read.Members->Items[Index].Kind;
		auto S = ReadNativeAccessibleControl(Bar, TAccessibleRole::Button, false, true);
		CheckNativeToolbarRead(Read);
		S.Name = ParseCaption(Item.Caption).Text;
		S.KeyboardShortcut = Item.Shortcut;
		S.Enabled = S.Enabled && Item.Enabled;
		S.HelpText = SplitHint(Item.Hint).Short;
		S.Focused = false;
		S.HasPopup = Item.HasPopup;
		const bool Runtime = Bar.GetMode() == TCreationMode::Runtime;
		if (Runtime && Kind != TToolBarButtonStyle::Separator && Item.Mnemonic)
		{
			S.AccessKey = L"Alt+";
			S.AccessKey.push_back(Item.Mnemonic);
		}
		S.Focusable = S.Focusable && S.Enabled && !Read.TrackBusy && Runtime && Kind != TToolBarButtonStyle::Separator;
		switch (Kind)
		{
			case TToolBarButtonStyle::Push:
				break;
			case TToolBarButtonStyle::Separator:
				S.Role = TAccessibleRole::Separator;
				break;
			case TToolBarButtonStyle::Check:
				S.Toggle = Item.Checked ? TAccessibleToggleState::On : TAccessibleToggleState::Off;
				break;
			case TToolBarButtonStyle::CheckGroup:
				S.Role = TAccessibleRole::RadioButton;
				S.Selected = Item.Checked;
				S.Toggle = Item.Checked ? TAccessibleToggleState::On : TAccessibleToggleState::Off;
				break;
			case TToolBarButtonStyle::DropDown:
				if (Item.HasPopup)
				{
					S.Expand = Item.Expanded ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
				}
				break;
		}
		if (Read.Window)
		{
			if (Kind != TToolBarButtonStyle::Separator && !Read.MenuLoop && ::GetFocus() == Read.Window)
				S.Focused = TToolbarAccessibilityAccess::Hot(Read) == Index;
			const auto Bounds = NativeToolbarBounds(Read, Index, S.Bounds);
			S.Offscreen = S.Offscreen || Bounds.Width <= 0 || Bounds.Height <= 0;
			S.Bounds = S.Offscreen ? TAccessibleBounds{} : Bounds;
		}
		CheckNativeToolbarRead(Read);
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		return {};
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		auto& Bar = NativeToolbarItemOwner(Owner_);
		const auto Read = TToolbarAccessibilityAccess::Capture(Bar);
		CheckNativeToolbarRead(Read);
		const auto Index = NativeToolbarIndex(Read, Owner_.GetIdentity());
		return TAccessibleReference{ TComponentRef<TComponent>(Bar), Read.Members->Items[Index].Group };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		return {};
	}

	void Execute(const TAccessibleRequest& R) override
	{
		RequirePart(R.Part);
		if (!std::holds_alternative<std::monostate>(R.Argument))
			throw std::invalid_argument("Toolbar commands do not accept a value.");
		auto& Bar = NativeToolbarItemOwner(Owner_);
		TToolbarAccessibilityAccess::Execute(Bar, *Owner_.Get(), R.Operation);
	}

private:
	void RequirePart(TAccessiblePartId Part) const
	{
		if (Part || !Owner_)
			throw std::out_of_range("The accessible toolbar item is unavailable.");
	}

	TComponentRef<TToolBarButton> Owner_;
};

class TNativeToolbarPeer final : public TNativePassivePeer
{
public:
	explicit TNativeToolbarPeer(TToolBar& Bar)
		: TNativePassivePeer(Bar, TAccessibleRole::ToolBar, true, false)
		, Owner_(Bar)
	{
		TNativeAccessibleSourceConfiguration Configuration;
		Configuration.Owner = Owner_;
		Configuration.Adapter = std::make_shared<const TNativeToolbarSourceAdapter>(Bar);
		TNativeAccessibilityAccess::SourceConfiguration(Bar) = std::move(Configuration);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
		if (Id)
		{
			auto& Bar = NativeToolbarOwner(Owner_);
			const auto View = TToolbarAccessibilityAccess::Capture(Bar);
			CheckNativeToolbarRead(View);
			(void)NativeToolbarGroup(View, Id);
			if (Bar.GetMode() == TCreationMode::Runtime)
				Patterns.Add(TAccessiblePattern::Selection);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& Bar = NativeToolbarOwner(Owner_);
		const auto Read = TToolbarAccessibilityAccess::Capture(Bar);
		auto S = TNativePassivePeer::ReadState(0);
		CheckNativeToolbarRead(Read);
		S.Orientation = TAccessibleOrientation::Horizontal;
		S.Focusable = S.Focusable && Bar.GetMode() == TCreationMode::Runtime;
		S.Focused = false;
		if (!Part)
		{
			if (Read.Window && !Read.MenuLoop && ::GetFocus() == Read.Window)
				S.Focused = !TToolbarAccessibilityAccess::Hot(Read);
			return S;
		}
		const auto& Group = NativeToolbarGroup(Read, Part);
		S.Role = TAccessibleRole::Group;
		S.Focusable = false;
		if (Read.Window)
		{
			std::optional<TAccessibleBounds> Union;
			for (auto I = Group.First; I < Group.First + Group.Count; ++I)
			{
				const auto B = NativeToolbarBounds(Read, I, S.Bounds);
				if (B.Width <= 0 || B.Height <= 0)
					continue;
				if (!Union)
					Union = B;
				else
				{
					const auto Right = std::max(Union->X + Union->Width, B.X + B.Width), Bottom = std::max(Union->Y + Union->Height, B.Y + B.Height);
					Union->X = std::min(Union->X, B.X);
					Union->Y = std::min(Union->Y, B.Y);
					Union->Width = Right - Union->X;
					Union->Height = Bottom - Union->Y;
				}
			}
			S.Offscreen = S.Offscreen || !Union;
			S.Bounds = S.Offscreen ? TAccessibleBounds{} : *Union;
		}
		CheckNativeToolbarRead(Read);
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		const auto Read = TToolbarAccessibilityAccess::Capture(NativeToolbarOwner(Owner_));
		CheckNativeToolbarRead(Read);
		std::vector<TAccessibleReference> Result;
		if (Part)
		{
			const auto& Group = NativeToolbarGroup(Read, Part);
			Result.reserve(Group.Count);
			for (auto I = Group.First; I < Group.First + Group.Count; ++I)
				Result.push_back({ Read.Members->Items[I].Item, 0 });
		}
		else
		{
			Result.reserve(Read.Members->Items.size());
			TAccessiblePartId Last = 0;
			for (const auto& Item : Read.Members->Items)
			{
				if (Item.Group)
				{
					if (Item.Group != Last)
						Result.push_back({ Owner_, Item.Group });
				}
				else
					Result.push_back({ Item.Item, 0 });
				Last = Item.Group;
			}
		}
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		if (!Part)
			return TNativePassivePeer::Parent(0);
		const auto Read = TToolbarAccessibilityAccess::Capture(NativeToolbarOwner(Owner_));
		CheckNativeToolbarRead(Read);
		(void)NativeToolbarGroup(Read, Part);
		return TAccessibleReference{ Owner_, 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		const auto Read = TToolbarAccessibilityAccess::Capture(NativeToolbarOwner(Owner_));
		CheckNativeToolbarRead(Read);
		std::vector<TAccessibleReference> Result;
		if (!Part)
			return Result;
		const auto& Group = NativeToolbarGroup(Read, Part);
		for (auto I = Group.First; I < Group.First + Group.Count; ++I)
			if (TToolbarAccessibilityAccess::Item(Read, I).Checked)
				Result.push_back({ Read.Members->Items[I].Item, 0 });
		return Result;
	}

private:
	TComponentRef<TToolBar> Owner_;
};
