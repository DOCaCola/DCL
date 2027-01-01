class TAccessibleAuxiliaryAdapter final : public Detail::TNativeAccessibleSourceAdapter
{
public:
	TAccessibleSnapshot Project(
		const Detail::TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, TAccessibleSnapshot Value) const override
	{
		const auto Physical = Detail::ReadNativeAccessibleControl(*Source.Input.Get(), TAccessibleRole::Pane, false, false);
		Value.Enabled = Value.Enabled && Physical.Enabled;
		Value.Visible = Physical.Visible;
		Value.Offscreen = Physical.Offscreen;
		Value.Focused = Physical.Focused;
		Value.Focusable = false;
		Value.Bounds = Physical.Bounds;
		if (Source.Kind == Detail::TNativeAccessibleSourceKind::Windowless)
		{
			RECT Bounds{};
			CHECK(GetClientRect(Source.Window, &Bounds));
			InflateRect(&Bounds, -8, -8);
			POINT Origin{};
			CHECK(ClientToScreen(Source.Window, &Origin));
			OffsetRect(&Bounds, Origin.x, Origin.y);
			Value.Bounds = { static_cast<double>(Bounds.left), static_cast<double>(Bounds.top), static_cast<double>(Bounds.right - Bounds.left),
				static_cast<double>(Bounds.bottom - Bounds.top) };
		}
		if (Part != Source.RootPart)
			Value.Bounds.Height /= 2;
		return Value;
	}

	std::optional<TAccessibleReference> Parent(const Detail::TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part,
		std::optional<TAccessibleReference> Semantic) const override
	{
		if (Part != Source.RootPart)
			return Semantic;
		auto* Parent = Source.Kind == Detail::TNativeAccessibleSourceKind::Windowless ? Source.Input.Get() : Source.Input.Get()->GetParent();
		return Parent ? std::optional<TAccessibleReference>{ { TComponentRef<TComponent>(*Parent), 0 } } : std::nullopt;
	}
};

class TAccessibleAuxiliaryHost final : public TCustomControl
{
public:
	TAccessibleAuxiliaryHost(TConstructionKey Key, TAccessibleViewsControl& Semantic, std::shared_ptr<TAccessibleViewsState> State, bool Windowless,
		TAccessiblePartId SemanticPart = 0, bool SelectedChild = false)
		: TCustomControl(Key)
		, Semantic_(Semantic)
		, State_(std::move(State))
		, Windowless_(Windowless)
		, SemanticPart_(SemanticPart)
		, SelectedChild_(SelectedChild)
	{
		auto Adapter = std::make_shared<const TAccessibleAuxiliaryAdapter>();
		if (Windowless)
			Detail::TNativeAccessibilityTestAccess::ConfigureChildSource(*this, Semantic, SemanticPart, Semantic.AuxiliaryPart, Adapter);
		else
			Detail::TNativeAccessibilityTestAccess::ConfigureSource(*this, Semantic, Adapter);
		State_->Renderers.emplace_back(*this);
		if (SelectedChild)
			State_->SelectionContainer = TComponentRef<TComponent>(*this);
	}

	void SetSelectionPresent(bool Value)
	{
		if (SelectionPresent_ == Value)
			return;
		TDispatchScope Dispatch(GetContext());
		CheckMutable();
		Detail::TAccessiblePublicationBatch Publication(GetContext());
		if (Semantic_)
			Detail::TNativeAccessibilityTestAccess::PrepareObservedReference(
				*this, { TComponentRef<TComponent>(*Semantic_.Get()), SemanticPart_ }, UiaClientsAreListening() != FALSE);
		SelectionPresent_ = Value;
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
	}

protected:
	void Paint(HDC Dc, const RECT& Bounds) override
	{
		++State_->AuxiliaryPaints;
		auto Area = Bounds;
		if (Windowless_)
			InflateRect(&Area, -8, -8);
		if (!Semantic_ || (SemanticPart_ && !State_->ExtraAlive))
			return;
		++State_->AuxiliaryModelPaints;
		PaintAccessibleView(Dc, Area, *State_);
		if (State_->IncludeExtraChild && State_->ExtraAlive)
		{
			RECT Header = Area;
			Header.bottom = (Header.top + Header.bottom) / 2;
			FillRect(Dc, &Header, GetSysColorBrush(COLOR_WINDOW));
			DrawTextW(Dc, State_->ExtraName.c_str(), -1, &Header, DT_LEFT);
		}
	}

	std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

private:
	friend class TAccessibleAuxiliaryHostPeer;
	TComponentRef<TAccessibleViewsControl> Semantic_;
	std::shared_ptr<TAccessibleViewsState> State_;
	bool Windowless_;
	TAccessiblePartId SemanticPart_;
	bool SelectedChild_;
	bool SelectionPresent_ = true;
};

class TAccessibleAuxiliaryHostPeer final : public TAccessiblePeer
{
public:
	explicit TAccessibleAuxiliaryHostPeer(TAccessibleAuxiliaryHost& Host)
		: TAccessiblePeer(Host)
		, Host_(Host)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		if (Id)
			throw std::out_of_range("Auxiliary host part missing.");
		if (Host_.Get()->SelectedChild_)
			return { TAccessiblePattern::Legacy, TAccessiblePattern::Selection };
		return { TAccessiblePattern::Legacy };
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		if (Part)
			throw std::out_of_range("Auxiliary host part missing.");
		auto Value = Detail::ReadNativeAccessibleControl(
			*Host_.Get(), Host_.Get()->SelectedChild_ ? TAccessibleRole::List : TAccessibleRole::Pane, false, false);
		if (Host_.Get()->SelectedChild_)
		{
			Value.SelectionPolicy.Required = true;
		}
		return Value;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		if (Part)
			throw std::out_of_range("Auxiliary host part missing.");
		const auto& Host = *Host_.Get();
		if (!Host.Semantic_ || (Host.SemanticPart_ && !Host.State_->ExtraAlive))
			return {};
		return { { TComponentRef<TComponent>(*Host.Semantic_.Get()), Host.SemanticPart_ } };
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId) const override
	{
		return TAccessibleReference{ TComponentRef<TComponent>(*Host_.Get()->GetParent()), 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		return Host_.Get()->SelectedChild_ && Host_.Get()->SelectionPresent_ ? Children(Part) : std::vector<TAccessibleReference>{};
	}

	void Execute(const TAccessibleRequest&) override
	{
		throw std::invalid_argument("The host is passive.");
	}

private:
	TComponentRef<TAccessibleAuxiliaryHost> Host_;
};

std::unique_ptr<TAccessiblePeer> TAccessibleAuxiliaryHost::CreateAccessibilityPeer()
{
	return std::make_unique<TAccessibleAuxiliaryHostPeer>(*this);
}

template<bool Windowless>
struct TAccessibleMultipleSourcesTag
{
};
