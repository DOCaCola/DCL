TPageControl& NativePageOwner(TComponentRef<TPageControl> Reference)
{
	auto* Owner = Reference.Get();
	if (!Owner)
		throw std::out_of_range("The accessible Page Control is unavailable.");
	return *Owner;
}

TPageControl& NativeSheetControl(TComponentRef<TTabSheet> Reference)
{
	auto* Sheet = Reference.Get();
	if (!Sheet)
		throw std::out_of_range("The accessible tab sheet is unavailable.");
	const auto Control = Sheet->GetPageControl();
	if (!Control || Sheet->GetOwner() != Control.Get())
		throw std::out_of_range("The accessible tab sheet is detached.");
	return *Control.Get();
}

struct TNativePageRead
{
	TComponentRef<TPageControl> Owner;
	HWND Window;
	std::uint64_t Native, Meaning, Revision;
	std::optional<TDpi> Dpi;

	explicit TNativePageRead(TPageControl& Control)
		: Owner(Control)
		, Window(Control.GetHandle())
		, Native(TNativeAccessibilityAccess::Generation(Control))
		, Meaning(TNativeAccessibilityAccess::Meaning(Control))
		, Revision(TPageAccessibilityAccess::Revision(Control))
		, Dpi(Control.GetWindowDpi())
	{
	}

	void Check() const
	{
		const auto* Control = Owner.Get();
		if (!Control || Control->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*Control) != Native)
			throw std::out_of_range("The accessible Page Control realization is unavailable.");
		if (TNativeAccessibilityAccess::Meaning(*Control) != Meaning || TPageAccessibilityAccess::Revision(*Control) != Revision ||
			Control->GetWindowDpi() != Dpi)
			throw std::logic_error("The accessible Page Control read was superseded.");
	}

	LRESULT SendTo(HWND Target, UINT Message, WPARAM W = 0, LPARAM L = 0) const
	{
		const auto Result = SendMessageW(Target, Message, W, L);
		Check();
		return Result;
	}

	LRESULT Send(UINT Message, WPARAM W = 0, LPARAM L = 0) const
	{
		return SendTo(Window, Message, W, L);
	}
};

TComponentRef<TTabSheet> PageAtNativeIndex(const TNativePageRead& Read, LRESULT Index)
{
	if (Index < 0)
		return {};
	TCITEMW Item{};
	Item.mask = TCIF_PARAM;
	if (!Read.Send(TCM_GETITEMW, static_cast<WPARAM>(Index), reinterpret_cast<LPARAM>(&Item)))
		return {};
	return TPageAccessibilityAccess::FromNativeId(*Read.Owner.Get(), static_cast<TComponentId>(Item.lParam));
}

std::optional<std::size_t> FindNativePageIndex(const TNativePageRead& Read, TComponentId Identity)
{
	const auto Count = Read.Send(TCM_GETITEMCOUNT);
	for (LRESULT I = 0; I < Count; ++I)
	{
		TCITEMW Item{};
		Item.mask = TCIF_PARAM;
		if (!Read.Send(TCM_GETITEMW, static_cast<WPARAM>(I), reinterpret_cast<LPARAM>(&Item)))
			throw std::runtime_error("The native tab identity read failed.");
		if (static_cast<TComponentId>(Item.lParam) == Identity)
			return static_cast<std::size_t>(I);
	}
	return {};
}

struct TNativePageScroll
{
	HWND Spin = nullptr;
	int Minimum = 0, Maximum = 0, Position = 0;
	double View = 100;
};

HWND NativePageOverflow(const TNativePageRead& Read)
{
	for (auto Child = GetWindow(Read.Window, GW_CHILD); Child; Child = GetWindow(Child, GW_HWNDNEXT))
	{
		wchar_t Name[64]{};
		RequireGeometry(GetClassNameW(Child, Name, 64), "GetClassName accessible tab overflow");
		Read.Check();
		if ((GetWindowLongPtrW(Child, GWL_STYLE) & WS_VISIBLE) && std::wstring_view(Name).find(L"updown") != std::wstring_view::npos)
			return Child;
	}
	return nullptr;
}

TNativePageScroll ReadNativePageScroll(const TNativePageRead& Read)
{
	TNativePageScroll Result;
	Result.Spin = NativePageOverflow(Read);
	if (!Result.Spin)
		return Result;
	Read.SendTo(Result.Spin, UDM_GETRANGE32, reinterpret_cast<WPARAM>(&Result.Minimum), reinterpret_cast<LPARAM>(&Result.Maximum));
	BOOL Error = FALSE;
	// The error out-value means there is no buddy caption to parse; position is valid.
	Result.Position = static_cast<int>(Read.SendTo(Result.Spin, UDM_GETPOS32, 0, reinterpret_cast<LPARAM>(&Error)));
	const auto Count = Read.Send(TCM_GETITEMCOUNT);
	RECT First{}, Last{}, Window{}, Spin{};
	RequireGeometry(static_cast<BOOL>(Read.Send(TCM_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&First))), "TCM_GETITEMRECT first accessible tab");
	RequireGeometry(static_cast<BOOL>(Read.Send(TCM_GETITEMRECT, Count - 1, reinterpret_cast<LPARAM>(&Last))), "TCM_GETITEMRECT last accessible tab");
	RequireGeometry(GetWindowRect(Read.Window, &Window), "GetWindowRect accessible tab strip");
	Read.Check();
	RequireGeometry(GetWindowRect(Result.Spin, &Spin), "GetWindowRect accessible tab overflow");
	Read.Check();
	const auto Extent = static_cast<double>(Last.right) - First.left;
	const auto Width = static_cast<double>(Window.right) - Window.left - (static_cast<double>(Spin.right) - Spin.left);
	if (Extent <= 0 || Width <= 0 || Result.Minimum > Result.Maximum || Result.Position < Result.Minimum || Result.Position > Result.Maximum)
		throw std::runtime_error("The native tab scroll metrics are invalid.");
	Result.View = 100.0 * Width / Extent;
	return Result;
}

TAccessibleScroll NativePageScroll(const TNativePageScroll& Native)
{
	TAccessibleScroll Result;
	if (!Native.Spin)
		return Result;
	Result.HorizontalScrollable = true;
	Result.HorizontalViewSize = Native.View;
	Result.HorizontalPercent = Native.Maximum == Native.Minimum
		? 0
		: 100.0 * (Native.Position - static_cast<double>(Native.Minimum)) / (Native.Maximum - static_cast<double>(Native.Minimum));
	return Result;
}

std::optional<int> PlanNativePageScroll(TPageControl& Control, const TAccessibleRequest& Request)
{
	const TNativePageRead Read(Control);
	const auto Native = ReadNativePageScroll(Read);
	const auto Amount = [](TAccessibleScrollAmount Value)
	{
		switch (Value)
		{
			case TAccessibleScrollAmount::None:
				return 0;
			case TAccessibleScrollAmount::SmallDecrement:
				return -1;
			case TAccessibleScrollAmount::SmallIncrement:
				return 1;
			case TAccessibleScrollAmount::LargeDecrement:
			case TAccessibleScrollAmount::LargeIncrement:
				throw std::logic_error("The tab strip does not support large scroll amounts.");
			default:
				throw std::invalid_argument("Invalid tab scroll amount.");
		}
	};
	int Target = Native.Position;
	if (Request.Operation == TAccessibleOperation::Scroll)
	{
		const auto* Value = std::get_if<TAccessibleScrollRequest>(&Request.Argument);
		if (!Value)
			throw std::invalid_argument("Tab scrolling requires scroll amounts.");
		const auto H = Amount(Value->Horizontal), V = Amount(Value->Vertical);
		if (V)
			throw std::logic_error("The tab strip cannot scroll vertically.");
		if (!Native.Spin)
			throw std::logic_error("The tab strip cannot scroll.");
		if (H < 0 && Target > Native.Minimum)
			--Target;
		if (H > 0 && Target < Native.Maximum)
			++Target;
	}
	else
	{
		const auto* Value = std::get_if<TAccessibleScrollPercent>(&Request.Argument);
		if (!Value || !std::isfinite(Value->Horizontal) || !std::isfinite(Value->Vertical) ||
			(Value->Horizontal != -1 && (Value->Horizontal < 0 || Value->Horizontal > 100)) ||
			(Value->Vertical != -1 && (Value->Vertical < 0 || Value->Vertical > 100)))
			throw std::invalid_argument("Invalid tab scroll percentage.");
		if (Value->Vertical != -1)
			throw std::logic_error("The tab strip cannot scroll vertically.");
		if (!Native.Spin)
			throw std::logic_error("The tab strip cannot scroll.");
		if (Value->Horizontal != -1)
			Target =
				Native.Minimum + static_cast<int>(std::llround((Native.Maximum - static_cast<double>(Native.Minimum)) * Value->Horizontal / 100.0));
	}
	if (Target == Native.Position)
		return {};
	if (Target < 0 || Target > USHRT_MAX)
		throw std::logic_error("The native tab scroll target cannot be represented by the thumb-position message.");
	return Target;
}

class TNativePageSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TNativePageSourceAdapter(TPageControl& Control)
		: TNativeAccessibleSourceAdapter(true)
		, Control_(Control)
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& Source) const override
	{
		if (!Control_ || !TNativeAccessibleSourceAdapter::Current(Source))
			return false;
		if (Source.Owner.Get() == Control_.Get())
			return true;
		const auto* Sheet = SheetOf(Source.Owner.Get());
		return Sheet && Sheet->GetOwner() == Control_.Get() && (Source.Kind != TNativeAccessibleSourceKind::Windowless || Sheet->GetTabVisible());
	}

	TComponent& InputOwner(const TNativeAccessiblePresentationSource& Source) const override
	{
		// Header enablement follows the tab strip; the content follows its sheet.
		return Source.Kind == TNativeAccessibleSourceKind::Windowless ? NativePageOwner(Control_)
																	  : TNativeAccessibleSourceAdapter::InputOwner(Source);
	}

	bool FragmentMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		const auto* Sheet = SheetOf(Reference.Owner.Get());
		if (Sheet && ((!Reference.Part && Sheet->GetTabVisible()) || Reference.Part == TPageAccessibilityAccess::Content(*Sheet)))
			return true;
		return TNativeAccessibleSourceAdapter::FragmentMember(Source, Reference);
	}

	std::optional<TAccessibleReference> OwnedWindow(const TNativeAccessiblePresentationSource&, HWND Window) const override
	{
		const auto& Control = NativePageOwner(Control_);
		const auto Active = Control.GetActivePage();
		if (Active && Active.Get()->GetHandle() == Window)
			return TAccessibleReference{ TComponentRef<TComponent>(*Active.Get()), TPageAccessibilityAccess::Content(*Active.Get()) };
		return {};
	}

	void Execute(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
	{
		// A tab may veto the switch. Transfer focus only after the new page is accepted.
		if (Source.Kind == TNativeAccessibleSourceKind::Windowless && Request.Operation == TAccessibleOperation::FocusInternal)
			TAccessibilityAccess::Peer(*Source.Owner.Get())->Execute(Request);
		else
			TNativeAccessibleSourceAdapter::Execute(Source, Request);
	}

	void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
	{
		if (Source.Owner.Get() == Control_.Get() &&
			(Request.Operation == TAccessibleOperation::Scroll || Request.Operation == TAccessibleOperation::SetScrollPercent))
			(void)PlanNativePageScroll(NativePageOwner(Control_), Request);
	}

	TNativeAccessiblePresentationReference Resolve(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		if (auto* Sheet = SheetOf(Reference.Owner.Get()); Sheet && !Reference.Part)
		{
			const auto Root = Source.Owner.Get() == Control_.Get() ? Source.shared_from_this() : Source.FragmentRoot.lock();
			if (!Root || !Root->Current())
				throw std::out_of_range("The accessible tab strip is unavailable.");
			return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, TPageAccessibilityAccess::Header(*Sheet), Root->Adapter), 0 };
		}
		return TNativeAccessibleSourceAdapter::Resolve(Source, Reference);
	}

	std::optional<TNativeAccessiblePresentationReference> FocusTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const override
	{
		if (Source.Kind == TNativeAccessibleSourceKind::Windowless)
			return {};
		auto& Control = NativePageOwner(Control_);
		if (Source.Owner.Get() != &Control)
			return TNativeAccessibleSourceAdapter::FocusTarget(Source, Part);
		if (Part || ::GetFocus() != Control.GetHandle())
			return {};
		const TNativePageRead Read(Control);
		const auto Index = Read.Send(TCM_GETCURFOCUS);
		if (!Source.Current())
			throw std::out_of_range("The accessible tab strip is unavailable.");
		const auto Page = PageAtNativeIndex(Read, Index);
		return Page ? std::optional<TNativeAccessiblePresentationReference>(Resolve(Source, { TComponentRef<TComponent>(*Page.Get()), 0 }))
					: std::nullopt;
	}

	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const override
	{
		if (Source.Kind == TNativeAccessibleSourceKind::Windowless)
			return {};
		auto& Control = NativePageOwner(Control_);
		if (Source.Owner.Get() != &Control)
			return TNativeAccessibleSourceAdapter::HitTarget(Source, Part, X, Y);
		if (Part || X < LONG_MIN || X > LONG_MAX || Y < LONG_MIN || Y > LONG_MAX)
			return {};
		const TNativePageRead Read(Control);
		const POINT Screen{ static_cast<LONG>(X), static_cast<LONG>(Y) };
		for (auto Child = GetWindow(Control.GetHandle(), GW_CHILD); Child; Child = GetWindow(Child, GW_HWNDNEXT))
		{
			if (!(GetWindowLongPtrW(Child, GWL_STYLE) & WS_VISIBLE))
				continue;
			RECT Bounds{};
			RequireGeometry(GetWindowRect(Child, &Bounds), "GetWindowRect tab child");
			Read.Check();
			if (PtInRect(&Bounds, Screen))
				return {};
		}
		TCHITTESTINFO Hit{};
		Hit.pt = Screen;
		RequireGeometry(ScreenToClient(Control.GetHandle(), &Hit.pt), "ScreenToClient accessible tab hit");
		const auto Index = Read.Send(TCM_HITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
		if (!Source.Current())
			throw std::out_of_range("The accessible tab strip is unavailable.");
		const auto Page = PageAtNativeIndex(Read, Index);
		return Page ? std::optional<TNativeAccessiblePresentationReference>(Resolve(Source, { TComponentRef<TComponent>(*Page.Get()), 0 }))
					: std::nullopt;
	}

private:
	TTabSheet* SheetOf(TComponent* Owner) const
	{
		if (!Owner || !Owner->GetClassIdentity().IsA(TTabSheet::StaticIdentity()))
			return nullptr;
		auto* Sheet = static_cast<TTabSheet*>(Owner);
		return Sheet->GetPageControl().Get() == Control_.Get() ? Sheet : nullptr;
	}

	TComponentRef<TPageControl> Control_;
};

class TNativeTabSheetPeer final : public TAccessiblePeer
{
public:
	explicit TNativeTabSheetPeer(TTabSheet& Sheet)
		: TAccessiblePeer(Sheet)
		, Sheet_(Sheet)
	{
		auto& Control = NativeSheetControl(Sheet_);
		TNativeAccessibleSourceConfiguration Configuration;
		Configuration.Owner = Sheet_;
		Configuration.RootPart = TPageAccessibilityAccess::Content(Sheet);
		Configuration.Adapter = std::make_shared<const TNativePageSourceAdapter>(Control);
		Configuration.LogicalRoot = TComponentRef<TWinControl>(Control);
		TNativeAccessibilityAccess::SourceConfiguration(Sheet) = std::move(Configuration);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		RequirePart(Id);
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy };
		if (!Id && NativeSheetControl(Sheet_).GetMode() == TCreationMode::Runtime)
			Patterns.Add(TAccessiblePattern::SelectionItem);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& Control = NativeSheetControl(Sheet_);
		auto& Sheet = *Sheet_.Get();
		RequirePart(Part);
		if (Part)
			return ReadNativeAccessibleControl(Sheet, TAccessibleRole::Pane, true, false);
		auto Result = ReadNativeAccessibleControl(Control, TAccessibleRole::TabItem, false, true);
		Result.Name = AccessibleCaption(Sheet.GetCaption());
		Result.Selected = Control.GetActivePage().Get() == &Sheet;
		Result.Focused = false;
		if (Control.HandleAllocated())
		{
			const TNativePageRead Read(Control);
			const auto Index = FindNativePageIndex(Read, Sheet.GetIdentity());
			if (!Index)
			{
				Result.Bounds = {};
				Result.Offscreen = true;
				return Result;
			}
			RECT Bounds{}, Client{};
			RequireGeometry(
				static_cast<BOOL>(Read.Send(TCM_GETITEMRECT, *Index, reinterpret_cast<LPARAM>(&Bounds))), "TCM_GETITEMRECT accessible tab");
			RequireGeometry(GetClientRect(Control.GetHandle(), &Client), "GetClientRect accessible tab");
			Read.Check();
			IntersectRect(&Bounds, &Bounds, &Client);
			POINT Origin{};
			RequireGeometry(ClientToScreen(Control.GetHandle(), &Origin), "ClientToScreen accessible tab");
			Read.Check();
			OffsetRect(&Bounds, Origin.x, Origin.y);
			if (const auto Child = NativePageOverflow(Read))
			{
				RECT Spin{};
				RequireGeometry(GetWindowRect(Child, &Spin), "GetWindowRect accessible tab overflow");
				Read.Check();
				if (Bounds.right > Spin.left && Bounds.bottom > Spin.top && Bounds.top < Spin.bottom)
					Bounds.right = std::max(Bounds.left, Spin.left);
			}
			const RECT Host{ static_cast<LONG>(Result.Bounds.X), static_cast<LONG>(Result.Bounds.Y),
				static_cast<LONG>(Result.Bounds.X + Result.Bounds.Width), static_cast<LONG>(Result.Bounds.Y + Result.Bounds.Height) };
			IntersectRect(&Bounds, &Bounds, &Host);
			Result.Bounds = { static_cast<double>(Bounds.left), static_cast<double>(Bounds.top), static_cast<double>(Bounds.right) - Bounds.left,
				static_cast<double>(Bounds.bottom) - Bounds.top };
			Result.Offscreen = Result.Offscreen || IsRectEmpty(&Bounds);
			Result.Focused = ::GetFocus() == Control.GetHandle() && Read.Send(TCM_GETCURFOCUS) == static_cast<LRESULT>(*Index);
		}
		else
		{
			Result.Bounds = {};
			Result.Offscreen = true;
		}
		return Result;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		return Part ? NativeAccessibleChildren(*Sheet_.Get()) : std::vector<TAccessibleReference>{};
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		return TAccessibleReference{ TComponentRef<TComponent>(NativeSheetControl(Sheet_)), 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		RequirePart(Part);
		return {};
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		RequirePart(Request.Part);
		if (Request.Part)
			throw std::invalid_argument("The tab content has no selection operation.");
		auto& Control = NativeSheetControl(Sheet_);
		if (!Sheet_.Get()->GetTabVisible() || Control.GetMode() != TCreationMode::Runtime || !Control.HandleAllocated() ||
			!TNativeAccessibilityAccess::InputAllowed(Control))
			throw std::logic_error("The accessible tab cannot accept input.");
		if (!std::holds_alternative<std::monostate>(Request.Argument))
			throw std::invalid_argument("Tab selection requires no argument.");
		const auto Source = TNativeAccessibilityAccess::CaptureSource(Control);
		const auto Selected = Control.GetActivePage().Get() == Sheet_.Get();
		switch (Request.Operation)
		{
			case TAccessibleOperation::Select:
				if (Selected)
					return;
				break;
			case TAccessibleOperation::FocusInternal:
				break;
			case TAccessibleOperation::AddToSelection:
				if (Selected)
					return;
				throw std::logic_error("The tab strip cannot add a second selected page.");
			case TAccessibleOperation::RemoveFromSelection:
				if (!Selected)
					return;
				throw std::logic_error("The tab strip requires its selected page.");
			default:
				throw std::invalid_argument("The accessible tab operation is unsupported.");
		}
		TPageAccessibilityAccess::Select(Control, Sheet_, Request.Operation == TAccessibleOperation::FocusInternal, Source);
	}

private:
	void RequirePart(TAccessiblePartId Part) const
	{
		if (!Sheet_ || (Part && Part != TPageAccessibilityAccess::Content(*Sheet_.Get())))
			throw std::out_of_range("The accessible tab sheet part is unavailable.");
	}

	TComponentRef<TTabSheet> Sheet_;
};

class TNativePagePeer final : public TNativePassivePeer
{
public:
	explicit TNativePagePeer(TPageControl& Control)
		: TNativePassivePeer(Control, TAccessibleRole::Tab, true, false)
		, Control_(Control)
	{
		TNativeAccessibleSourceConfiguration Configuration;
		Configuration.Owner = Control_;
		Configuration.Adapter = std::make_shared<const TNativePageSourceAdapter>(Control);
		TNativeAccessibilityAccess::SourceConfiguration(Control) = std::move(Configuration);
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
		if (GetControl(Id).GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::Selection);
			Patterns.Add(TAccessiblePattern::Scroll);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto Result = TNativePassivePeer::ReadState(Part);
		auto& Control = NativePageOwner(Control_);
		if (Result.Focused)
		{
			const TNativePageRead Read(Control);
			Result.Focused = !PageAtNativeIndex(Read, Read.Send(TCM_GETCURFOCUS));
		}
		const auto Position = Control.GetTabPosition();
		Result.Orientation =
			Position == TTabPosition::Left || Position == TTabPosition::Right ? TAccessibleOrientation::Vertical : TAccessibleOrientation::Horizontal;
		if (Control.GetMode() == TCreationMode::Runtime)
		{
			const auto Active = Control.GetActivePage();
			Result.SelectionPolicy = { false, !Active || Active.Get()->GetTabVisible() };
			Result.Scroll = TAccessibleScroll{};
			if (Control.HandleAllocated())
				Result.Scroll = NativePageScroll(ReadNativePageScroll(TNativePageRead(Control)));
		}
		return Result;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		if (Part)
			throw std::out_of_range("The accessible Page Control part is unavailable.");
		auto& Control = NativePageOwner(Control_);
		std::vector<TAccessibleReference> Result;
		Result.reserve(Control.GetPageCount() + 1);
		if (const auto Active = Control.GetActivePage())
			Result.push_back({ TComponentRef<TComponent>(*Active.Get()), TPageAccessibilityAccess::Content(*Active.Get()) });
		for (std::size_t I = 0; I < Control.GetPageCount(); ++I)
			if (Control.GetPage(I).GetTabVisible())
				Result.push_back({ TComponentRef<TComponent>(Control.GetPage(I)), 0 });
		return Result;
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		if (Part)
			throw std::out_of_range("The accessible Page Control part is unavailable.");
		const auto Active = NativePageOwner(Control_).GetActivePage();
		return Active && Active.Get()->GetTabVisible() ? std::vector<TAccessibleReference>{ { TComponentRef<TComponent>(*Active.Get()), 0 } }
													   : std::vector<TAccessibleReference>{};
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		auto& Control = NativePageOwner(Control_);
		if (Request.Part || (Request.Operation != TAccessibleOperation::Scroll && Request.Operation != TAccessibleOperation::SetScrollPercent))
			throw std::invalid_argument("The accessible Page Control operation is unsupported.");
		if (Control.GetMode() != TCreationMode::Runtime || !Control.HandleAllocated() || !TNativeAccessibilityAccess::InputAllowed(Control))
			throw std::logic_error("The accessible Page Control cannot accept input.");
		const auto Source = TNativeAccessibilityAccess::CaptureSource(Control);
		const TNativePageRead Read(Control);
		const auto Current = [&]
		{
			return TNativeAccessibilityAccess::SourceCurrent(Source);
		};
		std::optional<int> Target;
		try
		{
			Target = PlanNativePageScroll(Control, Request);
		}
		catch (...)
		{
			if (!Current())
				return;
			throw;
		}
		if (!Current() || !Target)
			return;
		TAccessiblePublicationBatch Publication(Control.GetContext());
		try
		{
			Read.Send(WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, *Target));
			if (!Current())
				return;
			const auto Actual = ReadNativePageScroll(Read);
			if (!Current())
				return;
			if (Actual.Position != *Target)
				throw std::runtime_error("The native tab scroll position differs from the requested header.");
		}
		catch (...)
		{
			if (!Current())
				return;
			throw;
		}
	}

private:
	TComponentRef<TPageControl> Control_;
};
