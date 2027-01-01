class TGraphicAccessiblePeer final : public TAccessiblePeer
{
public:
	TGraphicAccessiblePeer(TGraphicControl& C, TAccessibleRole Role)
		: TAccessiblePeer(C)
		, Owner_(C)
		, Role_(Role)
		, IsSpeedButton_(C.GetClassIdentity().IsA(TSpeedButton::StaticIdentity()))
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		const auto& C = Get(Id);
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy };
		if (IsSpeedButton_ && C.GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::Invoke);
			if (static_cast<const TSpeedButton&>(C).GetGroupIndex())
				Patterns.Add(TAccessiblePattern::Toggle);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		const auto& C = Get(Part);
		TAccessibleSnapshot S;
		S.Role = Role_;
		S.HelpText = AccessibleHint(C);
		S.Name = AccessibleCaption(C.GetCaption());
		if (IsSpeedButton_ && C.GetMode() == TCreationMode::Runtime)
		{
			const auto& Button = static_cast<const TSpeedButton&>(C);
			if (Button.GetGroupIndex())
				S.Toggle = Button.GetDown() ? TAccessibleToggleState::On : TAccessibleToggleState::Off;
			S.Description = std::wstring(Button.GetHint());
			if (const auto Key = ParseCaption(Button.GetCaption()).Mnemonic)
			{
				S.AccessKey = L"Alt+";
				S.AccessKey += Key;
			}
		}
		S.Enabled = C.GetEnabled();
		S.Visible = C.GetVisible();
		const auto* Parent = C.GetParent();
		if (!Parent || !Parent->HandleAllocated())
			return S;
		const auto ParentState = ReadNativeAccessibleControl(*Parent, TAccessibleRole::Pane, false, false);
		S.Enabled = S.Enabled && ParentState.Enabled;
		S.Visible = S.Visible && ParentState.Visible;
		const auto Bounds = C.GetNativeBounds();
		if (!Bounds)
			return S;
		POINT Origin{ Bounds->Left, Bounds->Top };
		RequireGeometry(ClientToScreen(Parent->GetHandle(), &Origin), "Graphic accessible screen position");
		RECT R{ Origin.x, Origin.y, Origin.x + Bounds->Width, Origin.y + Bounds->Height };
		RECT Clip{};
		RequireGeometry(GetClientRect(Parent->GetHandle(), &Clip), "Graphic accessible client bounds");
		POINT Client{};
		RequireGeometry(ClientToScreen(Parent->GetHandle(), &Client), "Graphic accessible client origin");
		OffsetRect(&Clip, Client.x, Client.y);
		RECT Clipped{};
		IntersectRect(&Clipped, &R, &Clip);
		const RECT Ancestor{ static_cast<LONG>(ParentState.Bounds.X), static_cast<LONG>(ParentState.Bounds.Y),
			static_cast<LONG>(ParentState.Bounds.X + ParentState.Bounds.Width), static_cast<LONG>(ParentState.Bounds.Y + ParentState.Bounds.Height) };
		IntersectRect(&R, &Clipped, &Ancestor);
		S.Bounds = { static_cast<double>(R.left), static_cast<double>(R.top), static_cast<double>(R.right) - R.left,
			static_cast<double>(R.bottom) - R.top };
		S.Offscreen = !S.Visible || ParentState.Offscreen || IsRectEmpty(&R);
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		Get(Part);
		return {};
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		const auto& C = Get(Part);
		if (auto* Parent = C.GetParent())
			return TAccessibleReference{ TComponentRef<TComponent>(*Parent), 0 };
		return {};
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		Get(Part);
		return {};
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		auto& C = Get(Request.Part);
		if (IsSpeedButton_)
		{
			auto& Button = static_cast<TSpeedButton&>(C);
			if (Request.Operation == TAccessibleOperation::Invoke || (Request.Operation == TAccessibleOperation::Toggle && Button.GetGroupIndex()))
			{
				if (C.GetMode() != TCreationMode::Runtime || !C.GetEnabled() || !C.GetVisible())
					throw std::logic_error("Speed button is unavailable.");
				ActivateSpeedButton(Button);
				return;
			}
		}
		throw std::invalid_argument("Graphic controls have no accessible action.");
	}

private:
	TGraphicControl& Get(TAccessiblePartId Part) const
	{
		auto* C = Owner_.Get();
		if (!C || Part)
			throw std::out_of_range("Graphic accessible part is unavailable.");
		return *C;
	}

	TComponentRef<TGraphicControl> Owner_;
	const TAccessibleRole Role_;
	const bool IsSpeedButton_;
};
