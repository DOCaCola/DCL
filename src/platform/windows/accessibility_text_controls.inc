class TLinkPeer final : public TWinControlAccessiblePeer
{
public:
	explicit TLinkPeer(TLinkLabel& Label)
		: TWinControlAccessiblePeer(Label, TAccessibleRole::Text, true, false)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		(void)ChildVariant(Id);
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
		if (Id && Native_ && GetControl(0).GetMode() == TCreationMode::Runtime)
			Patterns.Add(TAccessiblePattern::Invoke);
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		const auto Child = ChildVariant(Part);
		auto State = TWinControlAccessiblePeer::ReadState(0);
		if (!Native_)
			return State;
		BSTR Name = nullptr;
		if (SUCCEEDED(Native_->get_accName(Child, &Name)) && Name)
		{
			State.Name.assign(Name, SysStringLen(Name));
			SysFreeString(Name);
		}
		if (!Part)
			return State;
		State.Role = TAccessibleRole::Link;
		VARIANT Flags{};
		if (SUCCEEDED(Native_->get_accState(Child, &Flags)) && Flags.vt == VT_I4)
		{
			State.Enabled = State.Enabled && !(Flags.lVal & STATE_SYSTEM_UNAVAILABLE);
			State.Focused = State.Focused && (Flags.lVal & STATE_SYSTEM_FOCUSED);
		}
		VariantClear(&Flags);
		long X{}, Y{}, Width{}, Height{};
		if (SUCCEEDED(Native_->accLocation(&X, &Y, &Width, &Height, Child)))
		{
			const auto Right = (std::min)(State.Bounds.X + State.Bounds.Width, static_cast<double>(X + Width));
			const auto Bottom = (std::min)(State.Bounds.Y + State.Bounds.Height, static_cast<double>(Y + Height));
			State.Bounds.X = (std::max)(State.Bounds.X, static_cast<double>(X));
			State.Bounds.Y = (std::max)(State.Bounds.Y, static_cast<double>(Y));
			State.Bounds.Width = (std::max)(0., Right - State.Bounds.X);
			State.Bounds.Height = (std::max)(0., Bottom - State.Bounds.Y);
		}
		else
			State.Bounds = {};
		State.Offscreen = State.Offscreen || !State.Bounds.Width || !State.Bounds.Height;
		return State;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
	{
		ChildVariant(Part);
		std::vector<TAccessibleReference> Result;
		if (!Part)
		{
			for (const auto Id : Parts_)
				Result.push_back({ TComponentRef<TComponent>(GetControl(0)), Id });
		}
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Part) const override
	{
		if (!Part)
			return TWinControlAccessiblePeer::Parent(0);
		ChildVariant(Part);
		return TAccessibleReference{ TComponentRef<TComponent>(GetControl(0)), 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Part) const override
	{
		ChildVariant(Part);
		return {};
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		auto& Label = static_cast<TLinkLabel&>(GetControl(0));
		const auto Child = ChildVariant(Request.Part);
		const auto State = Read(Request.Part);
		if (!Request.Part || !State.Enabled || !State.Patterns.Contains(TAccessiblePattern::Invoke) ||
			!TNativeAccessibilityAccess::InputAllowed(Label))
			throw std::logic_error("Link is unavailable for input.");
		if (Request.Operation == TAccessibleOperation::Invoke)
		{
			Label.ActivateLink(Child.lVal - 1);
		}
		else if (Request.Operation == TAccessibleOperation::FocusInternal)
		{
			if (!TNativeAccessibilityAccess::CanFocus(Label) || FAILED(Native_->accSelect(SELFLAG_TAKEFOCUS, Child)))
				throw std::logic_error("Cannot focus link.");
		}
		else
			throw std::invalid_argument("Unsupported link operation.");
	}

private:
	VARIANT ChildVariant(TAccessiblePartId Part) const
	{
		const auto& Label = static_cast<const TLinkLabel&>(GetControl(0));
		const HWND Window = Label.GetHandle();
		if (Window != Window_ || Revision_ != Label.LinkRevision_)
		{
			Microsoft::WRL::ComPtr<IAccessible> Native;
			std::vector<TAccessiblePartId> Parts;
			if (Window)
			{
				// Ask SysLink directly for the accessible names and bounds of its parsed anchors.
				const auto Proc = reinterpret_cast<WNDPROC>(GetClassLongPtrW(Window, GCLP_WNDPROC));
				const auto Result = CallWindowProcW(Proc, Window, WM_GETOBJECT, 0, static_cast<LPARAM>(OBJID_CLIENT));
				long Count{};
				if (!Result || FAILED(ObjectFromLresult(Result, IID_IAccessible, 0, reinterpret_cast<void**>(Native.GetAddressOf()))) ||
					FAILED(Native->get_accChildCount(&Count)))
					throw std::runtime_error("Cannot read native link accessibility.");
				for (long Index = 0; Index < Count; ++Index)
					Parts.push_back(TAccessibilityAccess::NewPartId(GetControl(0)));
			}
			Window_ = Window;
			Revision_ = Label.LinkRevision_;
			Native_ = std::move(Native);
			Parts_ = std::move(Parts);
		}
		VARIANT Child{};
		Child.vt = VT_I4;
		Child.lVal = CHILDID_SELF;
		if (Part)
		{
			const auto It = std::find(Parts_.begin(), Parts_.end(), Part);
			if (It == Parts_.end())
				throw std::out_of_range("The accessible link is unavailable.");
			Child.lVal = static_cast<long>(It - Parts_.begin() + 1);
		}
		return Child;
	}

	mutable HWND Window_{};
	mutable std::uint64_t Revision_{};
	mutable Microsoft::WRL::ComPtr<IAccessible> Native_;
	mutable std::vector<TAccessiblePartId> Parts_;
};

class TRichEditPeer final : public TWinControlAccessiblePeer
{
public:
	explicit TRichEditPeer(TRichEdit& Edit)
		: TWinControlAccessiblePeer(Edit, TAccessibleRole::Edit, true, false)
	{
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
		if (GetControl(Id).GetMode() == TCreationMode::Runtime)
		{
			Patterns.Add(TAccessiblePattern::Value);
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
	{
		auto State = TWinControlAccessiblePeer::ReadState(Part);
		auto& Edit = static_cast<TRichEdit&>(GetControl(Part));
		State.Value = JoinRichLines(Edit.GetLines());
		State.ReadOnly = Edit.GetReadOnly();
		return State;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		const auto State = Read(Request.Part);
		auto& Edit = static_cast<TRichEdit&>(GetControl(Request.Part));
		if (!Edit.HandleAllocated() || State.ReadOnly || !State.Enabled || !State.Patterns.Contains(TAccessiblePattern::Value) ||
			!TNativeAccessibilityAccess::InputAllowed(Edit))
			throw std::logic_error("Rich edit is unavailable for input.");
		const auto* Value = std::get_if<std::wstring>(&Request.Argument);
		if (Request.Operation != TAccessibleOperation::SetValue || !Value)
			throw std::invalid_argument("Rich edit requires a text value.");
		Edit.SetLines(SplitRichLines(*Value));
	}
};
