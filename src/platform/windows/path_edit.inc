TPathEdit::TPathEdit(TConstructionKey Key)
	: TCustomEditBox(Key)
{
}

TPathEdit::~TPathEdit() noexcept = default;

std::wstring_view TPathEdit::GetText() const
{
	return GetCaption();
}

void TPathEdit::SetText(std::wstring_view Value)
{
	AssignText(Value);
}

void TPathEdit::ApplyCaption(const std::wstring& Value)
{
	TWinControl::ApplyCaption(Value);
	Detail::TEditAccess::Project(*this, Value);
}

TPathKind TPathEdit::GetPathKind() const
{
	GetContext().CheckThread();
	return Kind_;
}

void TPathEdit::SetPathKind(TPathKind Value)
{
	CheckMutable();
	if (Value != TPathKind::File && Value != TPathKind::Folder)
		throw std::out_of_range("Invalid PathKind.");
	if (Kind_ != Value)
	{
		Kind_ = Value;
		UpdateCompletion();
	}
}

TAutoCompleteMode TPathEdit::GetAutoCompleteMode() const
{
	GetContext().CheckThread();
	return Mode_;
}

void TPathEdit::SetAutoCompleteMode(TAutoCompleteMode Value)
{
	CheckMutable();
	if (Value < TAutoCompleteMode::None || Value > TAutoCompleteMode::SuggestAppend)
		throw std::out_of_range("Invalid AutoCompleteMode.");
	if (Mode_ != Value)
	{
		Mode_ = Value;
		UpdateCompletion();
	}
}

std::wstring_view TPathEdit::GetDialogTitle() const
{
	GetContext().CheckThread();
	return DialogTitle_;
}

void TPathEdit::SetDialogTitle(std::wstring_view Value)
{
	CheckMutable();
	TControl::ValidateCaption(Value);
	DialogTitle_ = Value;
}

void TPathEdit::UpdateCompletion()
{
	const auto& P = Detail::TEditAccess::Parts(*this);
	if (!P.Right)
		return;
	EnableWindow(P.Right, !GetReadOnly());
	if (GetMode() == TCreationMode::Design || GetReadOnly() || Mode_ == TAutoCompleteMode::None)
	{
		if (Completion_)
			TCompletion::Check(Completion_->Edit->Enable(FALSE));
		return;
	}
	if (!Completion_)
		Completion_ = std::make_unique<TCompletion>(P.Editor, *Detail::TNativeSession::Acquire(GetContext()));
	Completion_->Configure(Kind_, Mode_);
}

void TPathEdit::CreateEditParts()
{
	auto& P = Detail::TEditAccess::Parts(*this);
	P.Right = Detail::TEditAccess::Child(*this, L"BUTTON", BS_PUSHBUTTON, 0, 4);
	SetWindowTextW(P.Right, L"…");
	UpdateCompletion();
}

void TPathEdit::PresentationChanged(const TPresentationChange& Change)
{
	TCustomEditBox::PresentationChanged(Change);
	if (Completion_ && (Change.Flags & (TPresentationChangeFlags::Colors | TPresentationChangeFlags::Theme)) != TPresentationChangeFlags::None)
		Completion_->UpdateColors();
}

void TPathEdit::NativeHandleDestroyed()
{
	Completion_.reset();
	TCustomEditBox::NativeHandleDestroyed();
}

void TPathEdit::ArrangeEditParts(RECT& Bounds, UINT Dpi)
{
	const int Width = (std::min<int>)(Bounds.right - Bounds.left, MulDiv(24, Dpi, 96));
	Bounds.right -= Width;
	Detail::PlaceEditPart(Detail::TEditAccess::Parts(*this).Right, Bounds.right, Bounds.top, Width, Bounds.bottom - Bounds.top);
}

bool TPathEdit::Browse()
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (!Detail::TEditAccess::Ready(*this) || GetReadOnly() || !IsWindowEnabled(GetHandle()))
		return false;
	const TComponentRef<TPathEdit> Self(*this);
	auto Value = PickPath();
	if (!Self || !Value || GetReadOnly())
		return false;
	AssignText(*Value);
	return true;
}

bool TPathEdit::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (Detail::TEditAccess::ButtonClick(*this, M, W, L))
	{
		Browse();
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeMessage(M, W, L, Result);
}

bool TPathEdit::NativeEditorMessage(HWND H, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (M == WM_KEYDOWN && W == VK_F4 && GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_SHIFT) >= 0)
	{
		if (!(L & (1L << 30)))
			Browse();
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeEditorMessage(H, M, W, L, Result);
}
