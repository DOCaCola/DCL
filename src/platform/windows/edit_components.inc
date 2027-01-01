struct TCustomEditBox::TParts
{
	HWND Editor = nullptr, Label = nullptr, Left = nullptr, Right = nullptr, Spin = nullptr;
	unsigned Updating = 0;
	unsigned ProjectedTextRevision = 0;
	// The pointer over the edit window, over the search button, and the search
	// button held down.
	bool FieldHot = false;
	bool ButtonHot = false;
	bool ButtonPressed = false;
	bool ClearGlyph = false;

	struct TButtonIcon
	{
		std::unique_ptr<std::remove_pointer_t<HICON>, decltype(&DestroyIcon)> Icon{ nullptr, DestroyIcon };
		std::optional<TNativeImageView> Source;
		int Index = -1;

		void Apply(HWND Button, TImageList* Images, int ImageIndex, TDpi Dpi)
		{
			if (!Images || ImageIndex < 0 || static_cast<std::size_t>(ImageIndex) >= Images->GetCount())
				ImageIndex = -1;
			if (ImageIndex == -1 && !Icon)
				return;
			std::optional<TNativeImageView> View;
			HICON Next = nullptr;
			if (ImageIndex >= 0)
			{
				View.emplace(Images->AcquireNativeView(Dpi));
				if (Source && Source->GetHandle() == View->GetHandle() && Index == ImageIndex)
					return;
				Next = ImageList_GetIcon(View->GetHandle(), ImageIndex, ILD_TRANSPARENT);
				if (!Next)
					NativeError("Get edit button icon");
			}
			const auto Style = GetWindowLongPtrW(Button, GWL_STYLE);
			if (Next)
				SetWindowLongPtrW(Button, GWL_STYLE, Style | BS_ICON);
			SendMessageW(Button, BM_SETIMAGE, IMAGE_ICON, reinterpret_cast<LPARAM>(Next));
			if (!Next)
				SetWindowLongPtrW(Button, GWL_STYLE, Style & ~BS_ICON);
			Icon.reset(Next);
			Source = std::move(View);
			Index = ImageIndex;
			InvalidateRect(Button, nullptr, TRUE);
		}
	};

	struct TButtonIcons
	{
		TButtonIcon Left, Right;
	};

	std::unique_ptr<TButtonIcons> Icons;

	void SetIcons(TImageList* Images, int LeftIndex, int RightIndex, TDpi Dpi)
	{
		if (Images && (LeftIndex >= 0 || RightIndex >= 0))
		{
			if (!Icons)
				Icons = std::make_unique<TButtonIcons>();
		}
		if (!Icons)
			return;
		Icons->Left.Apply(Left, Images, LeftIndex, Dpi);
		Icons->Right.Apply(Right, Images, RightIndex, Dpi);
		if (!Icons->Left.Icon && !Icons->Right.Icon)
			Icons.reset();
	}
};

struct TMaskEdit::TMask
{
	std::wstring Source;
	std::optional<std::wstring> BeforeEdit;
	Detail::TMaskPattern Pattern;

	explicit TMask(std::wstring_view Value)
		: Source(Value)
		, Pattern(Value)
	{
	}

	std::wstring Normalize(std::wstring_view Text) const
	{
		return Pattern.Empty() ? std::wstring(Text) : Pattern.Value(Pattern.Format(Text));
	}
};

TCustomEditBox::TCustomEditBox(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::CompoundEdit, TConstructionModes::RuntimeAndDesign)
	, Parts_(std::make_unique<TParts>())
	, OnChange_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 140, 24 });
}

TCustomEditBox::~TCustomEditBox() noexcept
{
	Detail::TEditAccess::Release(*this);
}

std::wstring TCustomEditBox::DisplayText() const
{
	return std::wstring(GetCaption());
}

bool TCustomEditBox::CommitText(std::wstring_view Text)
{
	SetCaption(Text);
	return true;
}

std::wstring TCustomEditBox::GetEditText() const
{
	GetContext().CheckThread();
	if (!Parts_->Editor)
		return DisplayText();
	const auto Size = GetWindowTextLengthW(Parts_->Editor);
	std::wstring Text(static_cast<std::size_t>(Size) + 1, L'\0');
	Text.resize(GetWindowTextW(Parts_->Editor, Text.data(), Size + 1));
	return Text;
}

bool TCustomEditBox::GetReadOnly() const
{
	GetContext().CheckThread();
	return ReadOnly_;
}

void Detail::TEditAccess::ProjectReadOnly(TCustomEditBox& C)
{
	if (C.Parts_->Editor)
	{
		SendMessageW(C.Parts_->Editor, EM_SETREADONLY, C.GetReadOnly(), 0);
		if (C.GetClassIdentity().IsA(TPathEdit::StaticIdentity()))
			static_cast<TPathEdit&>(C).UpdateCompletion();
	}
}

void TCustomEditBox::SetReadOnly(bool Value)
{
	CheckMutable();
	ReadOnly_ = Value;
	Detail::TEditAccess::ProjectReadOnly(*this);
}

void TCustomEditBox::ProjectInput(TComponent& Owner)
{
	auto& Edit = static_cast<TCustomEditBox&>(Owner);
	if (const auto Editor = Edit.Parts_->Editor)
		Edit.ApplyInputOptions(Editor);
}

void TCustomEditBox::ApplyInputOptions(HWND Editor)
{
	Detail::SetEditCase(Editor, CharCase_);
	SendMessageW(Editor, EM_LIMITTEXT, MaxLength_, 0);
}

TEditCharCase TCustomEditBox::GetCharCase() const
{
	GetContext().CheckThread();
	return CharCase_;
}

void TCustomEditBox::SetCharCase(TEditCharCase Value)
{
	CheckMutable();
	Detail::ValidateEditCase(static_cast<std::int64_t>(Value));
	if (CharCase_ == Value)
		return;
	CharCase_ = Value;
	ProjectInput(*this);
}

std::size_t TCustomEditBox::GetMaxLength() const
{
	GetContext().CheckThread();
	return MaxLength_;
}

void TCustomEditBox::SetMaxLength(std::size_t Value)
{
	CheckMutable();
	Detail::ValidateEditLimit(Value);
	if (MaxLength_ == Value)
		return;
	MaxLength_ = Value;
	ProjectInput(*this);
}

std::wstring_view TCustomEditBox::GetTextHint() const
{
	GetContext().CheckThread();
	return TextHint_;
}

void Detail::TEditAccess::ValidateTextHint(std::wstring_view Value)
{
	if (Value.find_first_of(L"\r\n") != Value.npos || Value.find(wchar_t{}) != Value.npos)
		throw std::invalid_argument("A text hint is a single line.");
}

void Detail::TEditAccess::ProjectTextHint(TCustomEditBox& C)
{
	const auto Editor = C.Parts_->Editor;
	if (!Editor)
		return;
	if (!SendMessageW(Editor, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(C.TextHint_.c_str())))
		NativeError("Set edit text hint");
	InvalidateRect(Editor, nullptr, TRUE);
}

void TCustomEditBox::SetTextHint(std::wstring_view Value)
{
	CheckMutable();
	Detail::TEditAccess::ValidateTextHint(Value);
	TextHint_ = Value;
	Detail::TEditAccess::ProjectTextHint(*this);
}

void TCustomEditBox::AssignText(std::wstring_view Value)
{
	TDispatchScope Dispatch(GetContext());
	const bool Changed = GetCaption() != Value;
	SetCaption(Value);
	if (Changed && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				OnChange_.Invoke();
			});
}

// Text projection suppresses feedback into the model. An explicit assignment still
// publishes the editor's EN_CHANGE after the new model value is available to handlers.
bool Detail::TEditAccess::Commit(TCustomEditBox& C, std::wstring_view Value)
{
	TDispatchScope Dispatch(C.GetContext());
	const TComponentRef<TCustomEditBox> Self(C);
	const auto Revision = C.Parts_->ProjectedTextRevision;
	if (!C.CommitText(Value))
		return false;
	if (Self && C.IsApplicationReady() && C.Parts_->ProjectedTextRevision != Revision)
		ApplicationCallback(
			[&]
			{
				C.OnChange_.Invoke();
			});
	return true;
}

TEvent<>& TCustomEditBox::GetOnChange() noexcept
{
	return OnChange_;
}

void TCustomEditBox::RefreshText()
{
	if (Parts_->Editor)
		Detail::TEditAccess::Project(*this, DisplayText());
}

void TButtonedEdit::ApplyCaption(const std::wstring& Value)
{
	TWinControl::ApplyCaption(Value);
	Detail::TEditAccess::Project(*this, Value);
}

void TSearchBox::ApplyCaption(const std::wstring& Value)
{
	TWinControl::ApplyCaption(Value);
	Detail::TEditAccess::Project(*this, Value);
}

void TMaskEdit::ApplyCaption(const std::wstring& Value)
{
	const auto Formatted = FormatText(Value);
	TWinControl::ApplyCaption(Value);
	Detail::TEditAccess::Project(*this, Formatted);
}

void TCustomEditBox::RefreshParts()
{
	Detail::TEditAccess::Layout(*this, 0);
}

void TCustomEditBox::Resize(TPixelSize Size)
{
	TWinControl::Resize(Size);
	RefreshParts();
}

void TCustomEditBox::PresentationChanged(const TPresentationChange& Change)
{
	TWinControl::PresentationChanged(Change);
	RefreshParts();
}

TMaskEdit::TMaskEdit(TConstructionKey Key)
	: TCustomEditBox(Key)
	, Mask_(std::make_unique<TMask>(L""))
{
}

TMaskEdit::~TMaskEdit() noexcept = default;

std::wstring_view TMaskEdit::GetEditMask() const
{
	GetContext().CheckThread();
	return Mask_->Source;
}

void TMaskEdit::ApplyInputOptions(HWND Editor)
{
	if (Mask_->Pattern.Empty())
		return TCustomEditBox::ApplyInputOptions(Editor);
	// The formatted string includes literal separators and unfilled slots. Only input slots may change case.
	Detail::SetEditCase(Editor, TEditCharCase::Normal);
	SendMessageW(Editor, EM_LIMITTEXT, Mask_->Pattern.Length(), 0);
}

void TMaskEdit::SetEditMask(std::wstring_view Value)
{
	CheckMutable();
	auto Next = std::make_unique<TMask>(Value);
	Next->Pattern.Format(GetCaption());
	Mask_.swap(Next);
	ProjectInput(*this);
	RefreshText();
}

std::wstring TMaskEdit::DisplayText() const
{
	return FormatText(GetCaption());
}

std::wstring TMaskEdit::FormatText(std::wstring_view Text) const
{
	return Mask_->Pattern.Format(Text);
}

bool TMaskEdit::GetMaskCompleted() const
{
	return Mask_->Pattern.Complete(GetEditText(), Mask_->Pattern.Prompt());
}

std::wstring_view TMaskEdit::GetText() const
{
	return GetCaption();
}

void TMaskEdit::SetText(std::wstring_view Value)
{
	AssignText(Mask_->Normalize(Value));
}

bool TMaskEdit::CommitText(std::wstring_view Text)
{
	return TCustomEditBox::CommitText(Mask_->Normalize(Text));
}

TLabeledEdit::TLabeledEdit(TConstructionKey Key)
	: TMaskEdit(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 160, 48 });
}

std::wstring_view TLabeledEdit::GetLabelCaption() const
{
	GetContext().CheckThread();
	return LabelCaption_;
}

void TLabeledEdit::SetLabelCaption(std::wstring_view Value)
{
	CheckMutable();
	ValidateCaption(Value);
	LabelCaption_ = Value;
	RefreshParts();
}

TLabelPosition TLabeledEdit::GetLabelPosition() const
{
	GetContext().CheckThread();
	return Position_;
}

void TLabeledEdit::SetLabelPosition(TLabelPosition Value)
{
	CheckMutable();
	if (Value < TLabelPosition::Above || Value > TLabelPosition::Right)
		throw std::invalid_argument("Unknown label position.");
	Position_ = Value;
	RefreshParts();
}

int TLabeledEdit::GetLabelSpacing() const
{
	GetContext().CheckThread();
	return Spacing_;
}

void TLabeledEdit::SetLabelSpacing(int Value)
{
	CheckMutable();
	if (Value < 0 || Value > 32767)
		throw std::out_of_range("Label spacing is outside its range.");
	Spacing_ = Value;
	RefreshParts();
}

TButtonedEdit::TButtonedEdit(TConstructionKey Key)
	: TCustomEditBox(Key)
	, OnLeft_(*this)
	, OnRight_(*this)
{
}

std::wstring_view TButtonedEdit::GetText() const
{
	return GetCaption();
}

void TButtonedEdit::SetText(std::wstring_view Value)
{
	AssignText(Value);
}

bool TButtonedEdit::GetLeftButtonVisible() const
{
	GetContext().CheckThread();
	return LeftVisible_;
}

bool TButtonedEdit::GetRightButtonVisible() const
{
	GetContext().CheckThread();
	return RightVisible_;
}

void TButtonedEdit::SetLeftButtonVisible(bool Value)
{
	CheckMutable();
	LeftVisible_ = Value;
	RefreshParts();
}

void TButtonedEdit::SetRightButtonVisible(bool Value)
{
	CheckMutable();
	RightVisible_ = Value;
	RefreshParts();
}

std::wstring_view TButtonedEdit::GetLeftButtonCaption() const
{
	GetContext().CheckThread();
	return LeftCaption_;
}

std::wstring_view TButtonedEdit::GetRightButtonCaption() const
{
	GetContext().CheckThread();
	return RightCaption_;
}

void TButtonedEdit::SetLeftButtonCaption(std::wstring_view Value)
{
	CheckMutable();
	ValidateCaption(Value);
	LeftCaption_ = Value;
	RefreshParts();
}

void TButtonedEdit::SetRightButtonCaption(std::wstring_view Value)
{
	CheckMutable();
	ValidateCaption(Value);
	RightCaption_ = Value;
	RefreshParts();
}

bool TButtonedEdit::GetLeftButtonEnabled() const
{
	GetContext().CheckThread();
	return LeftEnabled_;
}

void TButtonedEdit::SetLeftButtonEnabled(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (LeftEnabled_ == Value)
		return;
	LeftEnabled_ = Value;
	RefreshParts();
}

int TButtonedEdit::GetLeftButtonImageIndex() const
{
	GetContext().CheckThread();
	return LeftImageIndex_;
}

void TButtonedEdit::SetLeftButtonImageIndex(int Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (LeftImageIndex_ == Value)
		return;
	LeftImageIndex_ = Detail::ItemImageIndex(Value);
	RefreshParts();
}

TComponentRef<TContextMenu> TButtonedEdit::GetLeftButtonDropDownMenu() const
{
	GetContext().CheckThread();
	return Menus_[0];
}

void TButtonedEdit::SetLeftButtonDropDownMenu(TComponentRef<TContextMenu> Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::TPopupAccess::SetControlMenu(*this, Menus_[0], Value);
}

bool TButtonedEdit::GetRightButtonEnabled() const
{
	GetContext().CheckThread();
	return RightEnabled_;
}

void TButtonedEdit::SetRightButtonEnabled(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (RightEnabled_ == Value)
		return;
	RightEnabled_ = Value;
	RefreshParts();
}

int TButtonedEdit::GetRightButtonImageIndex() const
{
	GetContext().CheckThread();
	return RightImageIndex_;
}

void TButtonedEdit::SetRightButtonImageIndex(int Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (RightImageIndex_ == Value)
		return;
	RightImageIndex_ = Detail::ItemImageIndex(Value);
	RefreshParts();
}

TComponentRef<TContextMenu> TButtonedEdit::GetRightButtonDropDownMenu() const
{
	GetContext().CheckThread();
	return Menus_[1];
}

void TButtonedEdit::SetRightButtonDropDownMenu(TComponentRef<TContextMenu> Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	Detail::TPopupAccess::SetControlMenu(*this, Menus_[1], Value);
}

std::span<const TComponentRef<TContextMenu>> TButtonedEdit::DropDownMenus() const
{
	return Menus_;
}

TComponentRef<TImageList> TButtonedEdit::GetImages() const
{
	GetContext().CheckThread();
	return Images_;
}

void TButtonedEdit::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Value.GetIdentity() == Images_.GetIdentity())
		return;
	Detail::TBoundImagesWrite<TButtonedEdit, RefreshImages> Write(*this, Images_, Value);
	Write.Publish();
	Write.Complete();
}

std::unique_ptr<TPreparedPropertyWrite> TButtonedEdit::PrepareImages(
	TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
{
	auto& C = Detail::DescriptorReceiver<TButtonedEdit>(Owner);
	return std::make_unique<Detail::TBoundImagesWrite<TButtonedEdit, RefreshImages>>(C, C.Images_, Detail::ButtonImageSource(V.front()));
}

void TButtonedEdit::RefreshImages(TButtonedEdit& Edit)
{
	Edit.RefreshParts();
}

std::shared_ptr<Detail::TPreparedImageClient> TButtonedEdit::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(Images_))
		return {};

	struct TRemap final : Detail::TPreparedImageClient
	{
		TComponentRef<TButtonedEdit> Self;
		TComponentRef<TImageList> Source;
		std::array<int, 2> Before, After;

		TRemap(TButtonedEdit& Edit, Detail::TImageSourceChange& Change)
			: Self(Edit)
			, Source(Edit.Images_)
			, Before{ Edit.LeftImageIndex_, Edit.RightImageIndex_ }
			, After(Before)
		{
			for (auto& Index : After)
			{
				Index = Change.Map(Source, Index);
				if (Index >= 0 && static_cast<std::size_t>(Index) >= Change.Count(Source))
					Index = -1;
			}
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Buttons;
		}

		bool IsCurrent() const override
		{
			auto* Edit = Self.Get();
			return Edit && Edit->Images_.Get() == Source.Get() && Before[0] == Edit->LeftImageIndex_ && Before[1] == Edit->RightImageIndex_;
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
			Self.Get()->LeftImageIndex_ = After[0];
			Self.Get()->RightImageIndex_ = After[1];
		}

		void Complete() override
		{
			if (Self)
				Self.Get()->RefreshParts();
		}
	};

	return std::make_shared<TRemap>(*this, Change);
}

TEvent<>& TButtonedEdit::GetOnLeftButtonClick() noexcept
{
	return OnLeft_;
}

TEvent<>& TButtonedEdit::GetOnRightButtonClick() noexcept
{
	return OnRight_;
}

THotKey::THotKey(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::HotKey, TConstructionModes::RuntimeAndDesign)
	, OnChange_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 140, 24 });
}

std::optional<TShortcut> THotKey::GetHotKey() const
{
	GetContext().CheckThread();
	if (!LOBYTE(HotKey_))
		return {};
	const auto Mod = HIBYTE(HotKey_);
	return TShortcut{ LOBYTE(HotKey_), bool(Mod & HOTKEYF_CONTROL), bool(Mod & HOTKEYF_SHIFT), bool(Mod & HOTKEYF_ALT) };
}

void THotKey::SetHotKey(std::optional<TShortcut> Value)
{
	if (!Value)
	{
		SetPackedHotKey(0);
		return;
	}
	if (!Value->Key || Value->Key > 255)
		throw std::out_of_range("Invalid virtual key.");
	const int Mod = (Value->Control ? HOTKEYF_CONTROL : 0) | (Value->Shift ? HOTKEYF_SHIFT : 0) | (Value->Alt ? HOTKEYF_ALT : 0);
	SetPackedHotKey(MAKEWORD(Value->Key, Mod));
}

std::wstring THotKey::GetHotKeyText() const
{
	const auto Key = GetHotKey();
	if (!Key)
		return {};
	std::wstring Text = Detail::TCommandAccess::ShortcutText(*Key);
	if (Detail::TCommandAccess::KeyName(Key->Key).empty())
		Text += L"VK" + std::to_wstring(Key->Key);
	return Text;
}

int Detail::TEditAccess::ParseHotKey(std::wstring_view Text)
{
	if (Text.empty())
		return 0;
	int Mod = 0;
	for (const auto& [Prefix, Flag] :
		std::array<std::pair<std::wstring_view, int>, 3>{ { { L"Ctrl+", HOTKEYF_CONTROL }, { L"Shift+", HOTKEYF_SHIFT }, { L"Alt+", HOTKEYF_ALT } } })
		if (Text.starts_with(Prefix))
		{
			Mod |= Flag;
			Text.remove_prefix(Prefix.size());
		}
	for (int K = 1; K <= 255; ++K)
	{
		const auto Name = TCommandAccess::KeyName(static_cast<std::uint16_t>(K));
		if (Text == (Name.empty() ? L"VK" + std::to_wstring(K) : Name))
			return MAKEWORD(K, Mod);
	}
	throw std::invalid_argument("Unknown key name. Use Ctrl+, Shift+ and Alt+ in that order.");
}

void THotKey::SetHotKeyText(std::wstring_view Text)
{
	SetPackedHotKey(Detail::TEditAccess::ParseHotKey(Text));
}

int THotKey::GetModifiers() const
{
	GetContext().CheckThread();
	return Modifiers_;
}

int THotKey::GetInvalidKeys() const
{
	GetContext().CheckThread();
	return InvalidKeys_;
}

TEvent<>& THotKey::GetOnChange() noexcept
{
	return OnChange_;
}

void THotKey::SetPackedHotKey(int Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Value < 0 || Value > 0xfff || (!LOBYTE(Value) && Value))
		throw std::invalid_argument("Invalid hotkey combination.");
	if (HotKey_ == Value)
		return;
	HotKey_ = Value;
	if (HandleAllocated())
		SendMessageW(GetHandle(), HKM_SETHOTKEY, Value, 0);
	if (IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				OnChange_.Invoke();
			});
}

bool THotKey::GetReadOnly() const
{
	GetContext().CheckThread();
	return ReadOnly_;
}

void THotKey::SetReadOnly(bool Value)
{
	CheckMutable();
	if (ReadOnly_ == Value)
		return;
	ReadOnly_ = Value;
	ReadOnlyChanged();
}

void THotKey::ReadOnlyChanged()
{
	if (HandleAllocated())
		InvalidateRect(GetHandle(), nullptr, TRUE);
	PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
}

void THotKey::SetInvalidKeys(int Value)
{
	CheckMutable();
	if (Value < 0 || Value > 255)
		throw std::out_of_range("Invalid hotkey rules.");
	InvalidKeys_ = Value;
	if (HandleAllocated())
		Detail::TEditAccess::ProjectHotKey(*this);
}

void THotKey::SetModifiers(int Value)
{
	CheckMutable();
	if (Value < 0 || Value > 15)
		throw std::out_of_range("Invalid replacement modifiers.");
	Modifiers_ = Value;
	if (HandleAllocated())
		Detail::TEditAccess::ProjectHotKey(*this);
}

void Detail::TEditAccess::ProjectHotKey(THotKey& C)
{
	SendMessageW(C.GetHandle(), HKM_SETRULES, C.InvalidKeys_, MAKELPARAM(C.Modifiers_, 0));
	SendMessageW(C.GetHandle(), HKM_SETHOTKEY, C.HotKey_, 0);
}

void Detail::TEditAccess::HotKeyChanged(THotKey& C)
{
	const auto Value = static_cast<int>(SendMessageW(C.GetHandle(), HKM_GETHOTKEY, 0, 0));
	if ((Value & 0x7ff) != C.HotKey_)
	{
		C.HotKey_ = Value & 0x7ff;
		ApplicationCallback(
			[&]
			{
				C.OnChange_.Invoke();
			});
	}
}
