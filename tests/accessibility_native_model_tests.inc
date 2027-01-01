struct TAccessibleViewsFixtureTag
{
};

struct TAccessibleViewsState
{
	TAccessibleViewId Current{};
	unsigned Reads = 0, Deliveries = 0, DeliveryDepth = 99;
	unsigned Factories = 0, Destructions = 0, PrimaryPaints = 0, AuxiliaryPaints = 0;
	unsigned AuxiliaryModelPaints = 0;
	std::vector<TComponentRef<TCustomControl>> Renderers;
	TComponentRef<TComponent> SelectionContainer;
	bool ExtraAlive = true;
	bool IncludeExtraChild = false;
	std::wstring ExtraName = L"extra";
	unsigned ExtraReads = 0;
	std::function<void()> OnRead;
};

void PaintAccessibleView(HDC Dc, RECT Bounds, const TAccessibleViewsState& State)
{
	const auto Brush = CreateSolidBrush(State.Current.Value ? RGB(73, 109, 151) : RGB(149, 93, 57));
	CHECK(Brush);
	FillRect(Dc, &Bounds, Brush);
	DeleteObject(Brush);
	DrawTextW(Dc, State.Current.Value == 0 ? L"A | 1\nB | 2" : L"A    B", -1, &Bounds, DT_LEFT);
}

class TAccessibleViewsControl final : public TCustomControl
{
public:
	TAccessibleViewsControl(TConstructionKey Key, std::shared_ptr<TAccessibleViewsState> State)
		: TCustomControl(Key)
		, AuxiliaryPart(Detail::TAccessibilityAccess::NewPartId(*this))
		, SemanticPart(Detail::TAccessibilityAccess::NewPartId(*this))
		, State_(std::move(State))
	{
	}

	const TAccessiblePartId AuxiliaryPart, SemanticPart;

	~TAccessibleViewsControl() override
	{
		for (const auto& Renderer : State_->Renderers)
			if (Renderer)
				Detail::TAccessibilityAccess::Changed(*Renderer.Get(), std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}

	void SetView(TAccessibleViewId Id)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (Id.Value != 0 && Id.Value != 1)
			throw std::invalid_argument("Unknown fixture view.");
		if (State_->Current == Id)
			return;
		State_->Current = Id;
		Invalidate();
		for (const auto& Renderer : State_->Renderers)
			if (Renderer)
				Renderer.Get()->Invalidate();
		const std::array Changes{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } };
		Detail::TAccessibilityAccess::Changed(*this, Changes);
	}

protected:
	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	void Paint(HDC Dc, const RECT& Bounds) override
	{
		++State_->PrimaryPaints;
		PaintAccessibleView(Dc, Bounds, *State_);
		if (State_->IncludeExtraChild && State_->ExtraAlive)
		{
			RECT Header = Bounds;
			Header.bottom = (Header.top + Header.bottom) / 2;
			FillRect(Dc, &Header, GetSysColorBrush(COLOR_WINDOW));
			DrawTextW(Dc, State_->ExtraName.c_str(), -1, &Header, DT_LEFT);
		}
	}

private:
	friend class TAccessibleViewsPeer;
	std::shared_ptr<TAccessibleViewsState> State_;
};

class TAccessibleViewsPeer final : public TAccessiblePeer
{
public:
	explicit TAccessibleViewsPeer(TAccessibleViewsControl& C)
		: TAccessiblePeer(C)
		, Owner_(C)
	{
	}

	~TAccessibleViewsPeer() override
	{
		if (Owner_)
			++Owner().State_->Destructions;
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto& C = Owner();
		if (Id && (Id != C.SemanticPart || !C.State_->ExtraAlive))
			throw std::out_of_range("Fixture part unavailable.");
		if (Id && C.State_->IncludeExtraChild)
			return { TAccessiblePattern::Legacy };
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy, TAccessiblePattern::MultipleView };
		if (C.State_->SelectionContainer)
			Patterns.Add(TAccessiblePattern::SelectionItem);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto& C = Owner();
		if (Part && (Part != C.SemanticPart || !C.State_->ExtraAlive))
			throw std::out_of_range("Fixture part unavailable.");
		++C.State_->Reads;
		if (Part)
			++C.State_->ExtraReads;
		auto S = Detail::ReadNativeAccessibleControl(C, TAccessibleRole::Pane, false, false);
		S.Name = L"View transport";
		if (Part && C.State_->IncludeExtraChild)
		{
			S.Name = C.State_->ExtraName;
			S.Role = TAccessibleRole::Text;
			S.Focusable = S.Focused = false;
			S.Bounds.Height /= 2;
			return S;
		}
		if (C.State_->SelectionContainer)
		{
			S.Role = TAccessibleRole::ListItem;
			S.Selected = true;
		}
		S.Views = TAccessibleViews{ C.State_->Current, { { { 0 }, L"Report" }, { { 1 }, L"Icon" } } };
		auto OnRead = std::move(C.State_->OnRead);
		if (OnRead)
			OnRead();
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		auto& C = Owner();
		if (!Part && C.State_->IncludeExtraChild && C.State_->ExtraAlive)
			return { { TComponentRef<TComponent>(C), C.SemanticPart } };
		return {};
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		auto& C = Owner();
		if (Part && C.State_->IncludeExtraChild)
			return TAccessibleReference{ TComponentRef<TComponent>(C), 0 };
		if (C.State_->SelectionContainer)
			return TAccessibleReference{ C.State_->SelectionContainer, 0 };
		if (auto* Parent = C.GetParent())
			return TAccessibleReference{ TComponentRef<TComponent>(*Parent), 0 };
		return {};
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId) const override
	{
		return {};
	}

	void Execute(const TAccessibleRequest& R) override
	{
		auto& C = Owner();
		if (R.Part && (R.Part != C.SemanticPart || !C.State_->ExtraAlive))
			throw std::out_of_range("Fixture part unavailable.");
		if (C.State_->SelectionContainer && (R.Operation == TAccessibleOperation::Select || R.Operation == TAccessibleOperation::AddToSelection))
		{
			if (!std::holds_alternative<std::monostate>(R.Argument))
				throw std::invalid_argument("Fixture selection requires no argument.");
			return;
		}
		if (R.Operation != TAccessibleOperation::SetCurrentView)
			throw std::invalid_argument("Unsupported fixture command.");
		++C.State_->Deliveries;
		C.State_->DeliveryDepth = Detail::TNativeAccessibilityTestAccess::ComDepth();
		C.SetView(std::get<TAccessibleViewId>(R.Argument));
	}

private:
	TAccessibleViewsControl& Owner() const
	{
		if (!Owner_)
			throw std::out_of_range("Fixture owner unavailable.");
		return *Owner_.Get();
	}

	TComponentRef<TAccessibleViewsControl> Owner_;
};

std::unique_ptr<TAccessiblePeer> TAccessibleViewsControl::CreateAccessibilityPeer()
{
	++State_->Factories;
	return std::make_unique<TAccessibleViewsPeer>(*this);
}

void AccessibilityPatternQueries()
{
	using Microsoft::WRL::ComPtr;
	using Access = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleViewsFixtureTag> Fixture;
	auto State = std::make_shared<TAccessibleViewsState>();
	auto& Root = *Fixture.Host();
	auto& C = Root.Create<TAccessibleViewsControl>(State);
	C.SetParent(&Root);
	State->IncludeExtraChild = true;
	RealizeHost(Root, TDesktopPolicy::Hidden);
	ComPtr<IAccessible> Msaa;
	CHECK(Access::ClientObject(C, IID_PPV_ARGS(&Msaa)) == S_OK && Msaa);
	ComPtr<IRawElementProviderSimple> Raw;
	CHECK(Access::Owned(C, IID_PPV_ARGS(&Raw)) == S_OK && Raw);
	if (!Raw)
		return;
	ComPtr<IRawElementProviderFragment> Fragment, Child;
	ComPtr<IRawElementProviderSimple> ChildRaw;
	CHECK(SUCCEEDED(Raw.As(&Fragment)) && SUCCEEDED(Fragment->Navigate(NavigateDirection_FirstChild, &Child)) && Child &&
		SUCCEEDED(Child.As(&ChildRaw)));
	if (!ChildRaw)
		return;
	const auto BeforeQueries = State->Reads;
	for (auto* Element : { Raw.Get(), ChildRaw.Get() })
	{
		for (auto Id : { UIA_LegacyIAccessiblePatternId, UIA_MultipleViewPatternId, UIA_ValuePatternId, UIA_GridPatternId })
		{
			ComPtr<IUnknown> Provider;
			CHECK(Element->GetPatternProvider(Id, &Provider) == S_OK);
			CHECK(static_cast<bool>(Provider) == (Id == UIA_LegacyIAccessiblePatternId || (Element == Raw.Get() && Id == UIA_MultipleViewPatternId)));
		}
	}
	std::printf("PATTERN_QUERY_READS elements=2 queries=8 snapshots=%u\n", State->Reads - BeforeQueries);
	CHECK(State->Reads == BeforeQueries);
	for (auto* Element : { Raw.Get(), ChildRaw.Get() })
	{
		VARIANT Value{};
		CHECK(Element->GetPropertyValue(UIA_IsMultipleViewPatternAvailablePropertyId, &Value) == S_OK && Value.vt == VT_BOOL &&
			Value.boolVal == (Element == Raw.Get() ? VARIANT_TRUE : VARIANT_FALSE));
		VariantClear(&Value);
	}
	for (const bool Selected : { false, true })
	{
		State->SelectionContainer = Selected ? TComponentRef<TComponent>(Root) : TComponentRef<TComponent>{};
		ComPtr<IUnknown> Provider;
		CHECK(Raw->GetPatternProvider(UIA_SelectionItemPatternId, &Provider) == S_OK && static_cast<bool>(Provider) == Selected);
	}
	CHECK(State->Reads == BeforeQueries);
	for (const auto* Name : { L"extra", L"new text" })
	{
		State->ExtraName = Name;
		VARIANT Value{};
		CHECK(ChildRaw->GetPropertyValue(UIA_NamePropertyId, &Value) == S_OK && Value.vt == VT_BSTR && std::wstring_view(Value.bstrVal) == Name);
		VariantClear(&Value);
	}
}

void AccessibilityNativeModel()
{
	using Microsoft::WRL::ComPtr;
	using Access = Detail::TNativeAccessibilityTestAccess;
	TNativeFixtureLease<TAccessibleViewsFixtureTag> Fixture;
	auto State = std::make_shared<TAccessibleViewsState>();
	auto& Root = *Fixture.Host();
	auto& C = Root.Create<TAccessibleViewsControl>(State);
	C.SetParent(&Root);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	ComPtr<IAccessible> Msaa;
	CHECK(Detail::TNativeAccessibilityTestAccess::ClientObject(C, IID_PPV_ARGS(&Msaa)) == S_OK && Msaa);
	ComPtr<IRawElementProviderSimple> Raw;
	CHECK(Access::Owned(C, IID_PPV_ARGS(&Raw)) == S_OK && Raw);
	if (!Raw)
		return;
	ComPtr<IUnknown> Pattern;
	CHECK(Raw->GetPatternProvider(UIA_MultipleViewPatternId, &Pattern) == S_OK && Pattern);
	if (!Pattern)
		return;
	ComPtr<IMultipleViewProvider> Views;
	CHECK(Pattern.As(&Views) == S_OK && Views);
	if (!Views)
		return;
	int Current = -1;
	CHECK(Views->get_CurrentView(&Current) == S_OK && Current == 0);
	for (int I = 0; I < 2; ++I)
	{
		BSTR Name = nullptr;
		CHECK(Views->GetViewName(I, &Name) == S_OK);
		CHECK(Name && std::wstring_view(Name, SysStringLen(Name)) == (I ? L"Icon" : L"Report"));
		SysFreeString(Name);
	}
	BSTR Unknown = nullptr;
	CHECK(Views->GetViewName(99, &Unknown) == E_INVALIDARG && !Unknown);
	SAFEARRAY* Ids = nullptr;
	CHECK(Views->GetSupportedViews(&Ids) == S_OK && Ids);
	if (Ids)
	{
		LONG Last = -1;
		VARTYPE Type = VT_EMPTY;
		CHECK(SafeArrayGetUBound(Ids, 1, &Last) == S_OK && Last == 1 && SafeArrayGetVartype(Ids, &Type) == S_OK && Type == VT_I4);
		for (LONG I = 0; I < 2; ++I)
		{
			LONG Id = -1;
			CHECK(SafeArrayGetElement(Ids, &I, &Id) == S_OK && Id == I);
		}
		SafeArrayDestroy(Ids);
	}
	CHECK(Views->SetCurrentView(99) == E_INVALIDARG && State->Deliveries == 0);
	const auto Before = Access::PropertyChanges(C);
	CHECK(Views->SetCurrentView(1) == S_OK && State->Current.Value == 1 && State->Deliveries == 1 && State->DeliveryDepth > 0);
	CHECK(Access::PropertyChanges(C) == Before + 1);
	CHECK(Views->SetCurrentView(1) == S_OK);
	CHECK(State->Deliveries == 2 && Access::PropertyChanges(C) == Before + 1);
	C.SetEnabled(false);
	CHECK(Views->SetCurrentView(0) == UIA_E_ELEMENTNOTENABLED);
	C.SetEnabled(true);
	CHECK(Views->SetCurrentView(0) == S_OK);
	C.ReleaseHandle();
	CHECK(State->Deliveries == 3 && State->Current.Value == 0);
	const auto Reads = State->Reads;
	CHECK(Views->get_CurrentView(&Current) == UIA_E_ELEMENTNOTAVAILABLE && State->Reads == Reads);
	CHECK(!Fixture.App().GetLastException());
	std::puts("ACCESSIBILITY_ABI6_MODEL multiple_view_methods=4 synchronous=1 invalid_id=1 disabled=1 no_op_quiet=1 stale_read=1");
}

void AccessibilityComponentPartSources()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Anchor = MakeComponent<TComponent>(TConstructionContext(Ui));
	const auto Before = Detail::TAccessibilityAccess::NewPartId(*Anchor);
	auto Node = MakeComponent<TTreeNode>(TConstructionContext(Ui));
	auto Menu = MakeComponent<TMenuItem>(TConstructionContext(Ui));
	auto Tool = MakeComponent<TToolBarButton>(TConstructionContext(Ui));
	auto Page = MakeComponent<TTabSheet>(TConstructionContext(Ui));
	CHECK(!Page->HandleAllocated());
	using Access = Detail::TNativeAccessibilityTestAccess;
	const auto Ids = Access::ComponentParts(*Node, *Menu, *Tool, *Page);
	CHECK(Access::ComponentParts(*Node, *Menu, *Tool, *Page) == Ids);
	for (std::size_t I = 0; I < Ids.size(); ++I)
		CHECK(Ids[I] == Before + I + 1);
	CHECK(Detail::TAccessibilityAccess::NewPartId(*Anchor) == Before + Ids.size() + 1);
	Node.reset();
	Node = MakeComponent<TTreeNode>(TConstructionContext(Ui));
	CHECK(Access::ComponentParts(*Node, *Menu, *Tool, *Page)[0] > Ids.back());
	Detail::TAccessibilityAccess::AdvancePartSequenceForTesting(Ui, std::numeric_limits<TAccessiblePartId>::max() - 1);
	CHECK(Throws<std::overflow_error>(
		[&]
		{
			(void)MakeComponent<TTabSheet>(TConstructionContext(Ui));
		}));
	CHECK(Throws<std::overflow_error>(
		[&]
		{
			(void)Detail::TAccessibilityAccess::NewPartId(*Anchor);
		}));
	CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
	std::puts("ACCESSIBILITY_COMPONENT_PART_SOURCES constructor_owned=1 ids=5 id_reads_quiet=1 nonreuse=1 partial_exhaustion_burned=1 no_native=1");
}
