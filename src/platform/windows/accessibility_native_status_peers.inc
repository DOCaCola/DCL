TStatusBar& NativeStatusOwner(const TComponentRef<TStatusBar>& Owner)
{
	auto* C = Owner.Get();
	if (!C)
		throw std::out_of_range("The accessible status bar is unavailable.");
	return *C;
}

std::size_t NativeStatusIndex(const TStatusAccessibleRead& Read, TAccessiblePartId Part)
{
	const auto Found = std::find(Read.Members->Slots.begin(), Read.Members->Slots.end(), Part);
	if (!Part || Found == Read.Members->Slots.end())
		throw std::out_of_range("The accessible status panel is unavailable.");
	return static_cast<std::size_t>(Found - Read.Members->Slots.begin());
}

void CheckNativeStatusRead(const TStatusAccessibleRead& Read)
{
	if (!TStatusAccessibilityAccess::Current(Read))
		throw std::out_of_range("The accessible status view was superseded.");
}

void CheckNativeStatusPanel(const TStatusAccessibleRead& Read, std::size_t Index)
{
	if (Read.Window &&
		(TStatusAccessibilityAccess::Query(Read, SB_ISSIMPLE) ||
			TStatusAccessibilityAccess::Query(Read, SB_GETPARTS) != static_cast<LRESULT>(Read.Members->Slots.size()) ||
			(HIWORD(TStatusAccessibilityAccess::Query(Read, SB_GETTEXTLENGTHW, Index)) & SBT_OWNERDRAW)))
		throw std::out_of_range("The installed status panel mode is unavailable.");
}

class TNativeStatusSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TNativeStatusSourceAdapter(TStatusBar& C)
		: Owner_(C)
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& Source) const override
	{
		auto* C = Owner_.Get();
		if (!C || !TNativeAccessibleSourceAdapter::Current(Source))
			return false;
		const auto Read = TStatusAccessibilityAccess::Capture(*C);
		if (!TStatusAccessibilityAccess::Current(Read))
			return false;
		return !Source.RootPart || std::find(Read.Members->Slots.begin(), Read.Members->Slots.end(), Source.RootPart) != Read.Members->Slots.end();
	}

	TNativeAccessiblePresentationReference Resolve(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		if (Reference.Owner.GetIdentity() != Owner_.GetIdentity())
			return TNativeAccessibleSourceAdapter::Resolve(Source, Reference);
		const auto Read = TStatusAccessibilityAccess::Capture(NativeStatusOwner(Owner_));
		CheckNativeStatusRead(Read);
		const auto Root = Source.FragmentRootSource();
		if (!Root || !Root->Current())
			throw std::out_of_range("The accessible status root is unavailable.");
		if (!Reference.Part)
			return { Root, 0 };
		(void)NativeStatusIndex(Read, Reference.Part);
		return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, Reference.Part, Root->Adapter), Reference.Part };
	}

	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const override
	{
		if (!Part)
		{
			const auto Read = TStatusAccessibilityAccess::Capture(NativeStatusOwner(Owner_));
			CheckNativeStatusRead(Read);
			const auto Hit = TStatusAccessibilityAccess::Query(Read, WM_NCHITTEST, 0, MAKELPARAM(static_cast<short>(X), static_cast<short>(Y)));
			if (Hit == HTBOTTOMRIGHT || Hit == HTBOTTOMLEFT)
				return TNativeAccessiblePresentationReference{ Source.shared_from_this(), 0 };
		}
		return TNativeAccessibleSourceAdapter::HitTarget(Source, Part, X, Y);
	}

	bool FocusAllowed(const TNativeAccessiblePresentationSource&, TAccessiblePartId) const override
	{
		return false;
	}

private:
	TComponentRef<TStatusBar> Owner_;
};

class TNativeStatusPeer final : public TNativePassivePeer
{
public:
	explicit TNativeStatusPeer(TStatusBar& C)
		: TNativePassivePeer(C, TAccessibleRole::StatusBar, false, false)
		, Owner_(C)
	{
		TNativeAccessibleSourceConfiguration Configuration;
		Configuration.Owner = Owner_;
		Configuration.Adapter = std::make_shared<const TNativeStatusSourceAdapter>(C);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Configuration);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (Id)
		{
			const auto View = TStatusAccessibilityAccess::Capture(NativeStatusOwner(Owner_));
			CheckNativeStatusRead(View);
			CheckNativeStatusPanel(View, NativeStatusIndex(View, Id));
		}
		return TWinControlAccessiblePeer::GetPatterns(0);
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& C = NativeStatusOwner(Owner_);
		const auto Read = TStatusAccessibilityAccess::Capture(C);
		auto S = TNativePassivePeer::ReadState(0);
		CheckNativeStatusRead(Read);
		S.Focused = false;
		if (!Part)
		{
			if (C.GetSimplePanel() && std::holds_alternative<TAutomaticAccessibleText>(C.GetAccessibleName()))
				S.Name = C.GetSimpleText();
			return S;
		}
		const auto Index = NativeStatusIndex(Read, Part);
		const auto& Panel = Read.Panels.GetPanel(Index);
		S.Role = TAccessibleRole::Text;
		S.Name = Panel.Text;
		switch (Panel.Kind)
		{
			case TStatusBarPanelKind::Normal:
				break;
			case TStatusBarPanelKind::Information:
				S.Description = L"Information";
				break;
			case TStatusBarPanelKind::Warning:
				S.Description = L"Warning";
				break;
			case TStatusBarPanelKind::Error:
				S.Description = L"Error";
				break;
		}
		if (!Read.Window)
			return S;
		const auto NativeBounds = TStatusAccessibilityAccess::PanelRect(Read, Index);
		RECT Bounds{ NativeBounds.Left, NativeBounds.Top, NativeBounds.Left + NativeBounds.Width, NativeBounds.Top + NativeBounds.Height };
		RECT Client{}, Within{};
		RequireGeometry(GetClientRect(Read.Window, &Client), "GetClientRect accessible status panel");
		CheckNativeStatusRead(Read);
		IntersectRect(&Within, &Bounds, &Client);
		POINT Origin{};
		RequireGeometry(ClientToScreen(Read.Window, &Origin), "ClientToScreen accessible status panel");
		CheckNativeStatusRead(Read);
		OffsetRect(&Within, Origin.x, Origin.y);
		const RECT Host{ static_cast<LONG>(S.Bounds.X), static_cast<LONG>(S.Bounds.Y), static_cast<LONG>(S.Bounds.X + S.Bounds.Width),
			static_cast<LONG>(S.Bounds.Y + S.Bounds.Height) };
		RECT Visible{};
		IntersectRect(&Visible, &Within, &Host);
		S.Offscreen = S.Offscreen || IsRectEmpty(&Visible);
		S.Bounds = S.Offscreen ? TAccessibleBounds{}
							   : TAccessibleBounds{ static_cast<double>(Visible.left), static_cast<double>(Visible.top),
									 static_cast<double>(Visible.right) - Visible.left, static_cast<double>(Visible.bottom) - Visible.top };
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		auto& C = NativeStatusOwner(Owner_);
		const auto Read = TStatusAccessibilityAccess::Capture(C);
		CheckNativeStatusRead(Read);
		if (Part)
		{
			(void)NativeStatusIndex(Read, Part);
			return {};
		}
		if (C.GetSimplePanel())
			return {};
		std::vector<TAccessibleReference> Result;
		Result.reserve(Read.Members->Slots.size());
		for (std::size_t I = 0; I < Read.Members->Slots.size(); ++I)
		{
			const auto Child = Read.Panels.GetPanel(I).Control;
			if (Child && Child.Get()->GetParent() == &C && Child.Get()->HandleAllocated() && Child.Get()->GetVisible())
				Result.push_back({ Child, 0 });
			else
				Result.push_back({ Owner_, Read.Members->Slots[I] });
		}
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		if (!Part)
			return TNativePassivePeer::Parent(0);
		const auto Read = TStatusAccessibilityAccess::Capture(NativeStatusOwner(Owner_));
		CheckNativeStatusRead(Read);
		(void)NativeStatusIndex(Read, Part);
		return TAccessibleReference{ Owner_, 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		const auto Read = TStatusAccessibilityAccess::Capture(NativeStatusOwner(Owner_));
		CheckNativeStatusRead(Read);
		if (Part)
			(void)NativeStatusIndex(Read, Part);
		return {};
	}

private:
	TComponentRef<TStatusBar> Owner_;
};
