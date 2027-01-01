namespace Detail
{
	struct TNativeOwnerStamp
	{
		std::shared_ptr<TNativeControlOwner> State;
		HWND Window;
		std::uint64_t Generation;
	};

	struct TNativeOwnerMessageFrame
	{
		TNativeSession& Session;
		const std::vector<TNativeOwnerStamp>* Previous;
		const MSG* PreviousMessage;

		TNativeOwnerMessageFrame(TNativeSession& S, const std::vector<TNativeOwnerStamp>& Stamps, const MSG& Message)
			: Session(S)
			, Previous(S.PendingBars)
			, PreviousMessage(S.PendingBarMessage)
		{
			S.PendingBars = &Stamps;
			S.PendingBarMessage = &Message;
		}

		~TNativeOwnerMessageFrame()
		{
			Session.PendingBars = Previous;
			Session.PendingBarMessage = PreviousMessage;
		}
	};

	bool TNativeControlOwnerAccess::InputMessage(UINT Message)
	{
		return Keyboard(Message) || Pointer(Message) || Message == WM_CONTEXTMENU || Message == WM_CANCELMODE || Message == WM_CAPTURECHANGED ||
			Message == WM_KILLFOCUS;
	}

	void TNativeControlOwnerAccess::Capture(TNativeSession& Session, std::vector<TNativeOwnerStamp>& Result) noexcept
	{
		Result.clear();
		for (const auto& Weak : Session.NativeOwners)
			if (auto State = Weak.lock())
				Result.push_back({ State, State->Window, State->InputMeaning });
	}

	bool TNativeControlOwnerAccess::Stale(const std::vector<TNativeOwnerStamp>& Stamps, const MSG& Message)
	{
		if (!InputMessage(Message.message))
			return false;
		for (const auto& S : Stamps)
			if (S.Window && S.Window == Message.hwnd)
				return !S.State->Self || S.State->Window != S.Window || S.State->InputMeaning != S.Generation;
		return false;
	}

	bool TNativeControlOwnerAccess::Stale(TWinControl& Control, HWND Window, UINT Message)
	{
		auto& Session = *Control.Session_;
		return Session.PendingBars && Session.PendingBarMessage && Session.PendingBarMessage->hwnd == Window &&
			Session.PendingBarMessage->message == Message && Stale(*Session.PendingBars, *Session.PendingBarMessage);
	}

	void TNativeControlOwnerAccess::RetrievedHook(const MSG& Message) noexcept
	{
		if (NativeOwnerRetrieveHook)
			try
			{
				NativeOwnerRetrieveHook(Message.hwnd, Message.message);
			}
			catch (...)
			{
				if (!NativeOwnerRetrieveFailure)
					NativeOwnerRetrieveFailure = std::current_exception();
			}
	}

	const std::shared_ptr<TNativeControlOwner>& TNativeControlOwnerAccess::State(const TWinControl& C)
	{
		return C.NativeOwner_;
	}

	bool TNativeControlOwnerAccess::NotifyParent(TWinControl& Parent, UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
	{
		HWND Source = nullptr;
		if (Message == WM_COMMAND && L)
			Source = reinterpret_cast<HWND>(L);
		else if (Message == WM_NOTIFY && L)
			Source = reinterpret_cast<NMHDR*>(L)->hwndFrom;
		else
			return false;
		auto* Child = Parent.NotificationSource(Source);
		if (!Child)
			return false;
		const auto Owner = Child->NativeOwner_;
		return Owner && Owner->Window == Source && Owner->NotifyParent(*Child, Message, W, L, Result);
	}
}

void TWinControl::ValidateControlId(std::uint16_t Value, TWinControl* Parent) const
{
	if (Value > 0x0fff || (Value && Kind_ == TNativeKind::Form))
		throw std::out_of_range("Control ID is outside the native child range.");
	if (Value && Parent)
		for (auto* Child : Parent->Controls_)
			if (auto* Window = Child->WindowControl(); Window && Window != this && Window->ControlId_ == Value)
				throw std::invalid_argument("Duplicate native sibling control ID.");
}

std::uint16_t TWinControl::GetControlId() const
{
	GetContext().CheckThread();
	return ControlId_;
}

void TWinControl::SetControlId(std::uint16_t Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("ControlId requires Runtime mode.");
	ValidateControlId(Value, Parent_);
	if (Value == ControlId_)
		return;
	std::optional<Detail::TCommandAccess::TInputRetirement> Input;
	if (NativeOwner_)
		if (auto* Form = NativeOwner_->CommandForm())
			Input.emplace(Detail::TCommandAccess::State(*Form));
	if (NativeOwner_)
		NativeOwner_->Retire(*this, false, true);
	if (Widget_)
	{
		if (Widget_->SeparateInputMeaning)
			Detail::TWidgetAccess::Purge(Widget_, Handle_, Widget_->Generation);
		Detail::TWidgetAccess::Advance(*Widget_);
	}
	if (Handle_)
	{
		SetLastError(0);
		if (!SetWindowLongPtrW(Handle_, GWLP_ID, Value) && GetLastError())
			NativeError("SetWindowLongPtrW control ID");
	}
	ControlId_ = Value;
}
