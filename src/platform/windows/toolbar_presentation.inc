std::wstring_view TToolBarButton::GetLocalCaption() const
{
	GetContext().CheckThread();
	return Caption_;
}

std::wstring_view TToolBarButton::GetLocalHint() const
{
	GetContext().CheckThread();
	return Hint_;
}

bool TToolBarButton::GetLocalEnabled() const
{
	GetContext().CheckThread();
	return Enabled_;
}

bool TToolBarButton::GetLocalChecked() const
{
	GetContext().CheckThread();
	return Checked_;
}

int TToolBarButton::GetLocalImageIndex() const
{
	GetContext().CheckThread();
	return ImageIndex_;
}

std::wstring_view TToolBarButton::GetCaption() const
{
	GetContext().CheckThread();
	if (Action_.GetIdentity())
	{
		auto* Action = Action_.Get();
		if (!Action)
			throw std::logic_error("Toolbar Action is unavailable.");
		return Action->GetCaption();
	}
	return Caption_;
}

std::wstring_view TToolBarButton::GetHint() const
{
	GetContext().CheckThread();
	if (Action_.GetIdentity())
	{
		auto* Action = Action_.Get();
		if (!Action)
			throw std::logic_error("Toolbar Action is unavailable.");
		return Action->GetHint();
	}
	return Hint_;
}

bool TToolBarButton::GetEnabled() const
{
	GetContext().CheckThread();
	return Action_.GetIdentity() ? Action_ && Action_.Get()->GetEnabled() : Enabled_;
}

bool TToolBarButton::GetChecked() const
{
	GetContext().CheckThread();
	return Action_.GetIdentity() ? Action_ && Action_.Get()->GetChecked() : Checked_;
}

int TToolBarButton::GetImageIndex() const
{
	GetContext().CheckThread();
	return Action_.GetIdentity() ? (Action_ ? Action_.Get()->GetImageIndex() : -1) : ImageIndex_;
}

TEvent<>& TToolBarButton::GetOnClick() noexcept
{
	return OnClick_;
}

void TToolBarButton::SetStyle(TToolBarButtonStyle Value)
{
	SetLocalPresentation(Value, Caption_, Hint_, ImageIndex_, Enabled_, Checked_);
}

void Detail::TBarAccess::ValidateLocal(
	TToolBarButton& Item, TToolBarButtonStyle Kind, std::wstring_view Caption, std::wstring_view Hint, int Index, bool Enabled, bool Checked)
{
	if (Kind < TToolBarButtonStyle::Push || Kind > TToolBarButtonStyle::DropDown)
		throw std::invalid_argument("Unknown toolbar kind.");
	Detail::TCommandAccess::Text(Caption, true);
	Detail::TCommandAccess::Text(Hint, false);
	if (Index < -1)
		throw std::out_of_range("Toolbar image index must be absent or nonnegative.");
	if (Kind == TToolBarButtonStyle::Separator &&
		(!Caption.empty() || !Hint.empty() || Index != -1 || !Enabled || Checked || Item.Action_.GetIdentity() || Item.Popup_.GetIdentity() ||
			Item.OnClick_.GetBindingKind() != TEventBindingKind::Empty))
		throw std::invalid_argument("A separator requires default presentation without action or click.");
	if (Kind != TToolBarButtonStyle::DropDown && Item.Popup_.GetIdentity())
		throw std::invalid_argument("Clear popup before changing toolbar kind.");
}

void TToolBarButton::SetLocalPresentation(
	TToolBarButtonStyle Kind, std::wstring_view Caption, std::wstring_view Hint, int Index, bool Enabled, bool Checked)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TBarAccess::ValidateLocal(*this, Kind, Caption, Hint, Index, Enabled, Checked);
	if (Kind == Kind_ && Caption == Caption_ && Hint == Hint_ && Index == ImageIndex_ && Enabled == Enabled_ && Checked == Checked_)
		return;
	std::wstring NewCaption(Caption), NewHint(Hint);
	if (auto* Bar = Detail::TBarAccess::Owner(*this))
		Detail::TBarAccess::ValidateItems(*Bar, this, Kind, Checked, Index, Action_);
	const bool Meaning =
		Kind != Kind_ || (!Action_.GetIdentity() && (Enabled != Enabled_ || Detail::CommandCaptionMeaningChanged(Caption_, Caption)));
	auto Plan = Detail::TBarAccess::PrepareItemChange(*this, Kind, Checked, Meaning, Kind != Kind_);
	Plan.CheckCurrent();
	Detail::TBarAccess::PublishLocal(*this, Kind, NewCaption, NewHint, Index, Enabled, Checked);
	Detail::TBarAccess::ItemChanged(*this, Plan);
}

void TToolBarButton::SetLocalCaption(std::wstring_view Value)
{
	SetLocalPresentation(Kind_, Value, Hint_, ImageIndex_, Enabled_, Checked_);
}

void TToolBarButton::SetLocalHint(std::wstring_view Value)
{
	SetLocalPresentation(Kind_, Caption_, Value, ImageIndex_, Enabled_, Checked_);
}

void TToolBarButton::SetLocalImageIndex(int Value)
{
	SetLocalPresentation(Kind_, Caption_, Hint_, Value, Enabled_, Checked_);
}

void TToolBarButton::SetLocalEnabled(bool Value)
{
	SetLocalPresentation(Kind_, Caption_, Hint_, ImageIndex_, Value, Checked_);
}

void TToolBarButton::SetLocalChecked(bool Value)
{
	SetLocalPresentation(Kind_, Caption_, Hint_, ImageIndex_, Enabled_, Value);
}
