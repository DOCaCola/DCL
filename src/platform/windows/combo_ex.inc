namespace Detail
{
	void ValidateComboRows(const TComboExItems& Items, int Index, TImageList* Images = nullptr)
	{
		if (Items.GetCount() > INT_MAX || Index < -1 || (Index >= 0 && static_cast<std::size_t>(Index) >= Items.GetCount()))
			throw std::out_of_range("Combo item index or list size is out of range.");
		std::set<int> Overlays;
		for (const auto& Row : Items.GetValues())
		{
			if (Row.Caption.size() > INT_MAX || Row.Caption.find_first_of(L"\r\n") != Row.Caption.npos ||
				Row.Caption.find(wchar_t{}) != Row.Caption.npos)
				throw std::invalid_argument("Combo captions require single-line text.");
			if (Row.Indent < 0)
				throw std::out_of_range("Combo indentation must be nonnegative.");
			for (int Slot : { Row.ImageIndex, Row.SelectedImageIndex, Row.OverlayImageIndex })
				if (Slot < -1 || (Images && Slot >= 0 && static_cast<std::size_t>(Slot) >= Images->GetCount()))
					throw std::out_of_range("Combo item image exceeds its image list.");
			if (Row.OverlayImageIndex >= 0)
				Overlays.insert(Row.OverlayImageIndex);
		}
		if (Overlays.size() > 15)
			throw std::out_of_range("A native image list supports fifteen overlay images.");
	}
} // namespace Detail

struct TComboBoxEx::TState
{
	TComboExItems Items;
	std::optional<TComboExItems> Installed;
	std::vector<int> Overlays;
	int Index = -1;
	TComboBoxStyle Style = TComboBoxStyle::DropDown;
	TComponentRef<TImageList> Images;
	std::optional<TNativeImageView> View;
	HIMAGELIST OverlayView = nullptr;
	bool Updating = false;

	~TState()
	{
		if (OverlayView)
			ImageList_Destroy(OverlayView);
	}
};

TComboBoxEx::TComboBoxEx(TConstructionKey K)
	: TWinControl(K, TNativeKind::ComboBoxEx, TConstructionModes::RuntimeAndDesign)
	, State_(std::make_unique<TState>())
	, DropDown_(*this)
	, SelectionChange_(*this)
	, EditChange_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 160, 24 });
}

TComboBoxEx::~TComboBoxEx() noexcept
{
	ReleaseImages();
}

const TComboExItems& TComboBoxEx::GetItems() const
{
	GetContext().CheckThread();
	return State_->Items;
}

int TComboBoxEx::GetItemIndex() const
{
	GetContext().CheckThread();
	return State_->Index;
}

TComboBoxStyle TComboBoxEx::GetStyle() const
{
	GetContext().CheckThread();
	return State_->Style;
}

TComponentRef<TImageList> TComboBoxEx::GetImages() const
{
	GetContext().CheckThread();
	return State_->Images;
}

HWND TComboBoxEx::ComboWindow() const
{
	return GetHandle() ? reinterpret_cast<HWND>(SendMessageW(GetHandle(), CBEM_GETCOMBOCONTROL, 0, 0)) : nullptr;
}

int TComboBoxEx::GetDropDownWidth() const
{
	GetContext().CheckThread();
	return DropDownWidth_;
}

void TComboBoxEx::SetDropDownWidth(int Value)
{
	CheckMutable();
	Detail::ValidateComboOption(Value, 0, 32767);
	if (DropDownWidth_ == Value)
		return;
	DropDownWidth_ = Value;
	ProjectDropDownWidth(*this);
}

void TComboBoxEx::ProjectDropDownWidth(TComponent& Owner)
{
	auto& C = static_cast<TComboBoxEx&>(Owner);
	if (const auto Window = C.ComboWindow())
		Detail::SetComboWidth(Window, C.DropDownWidth_, *C.GetWindowDpi());
}

int TComboBoxEx::GetDropDownCount() const
{
	GetContext().CheckThread();
	return DropDownCount_;
}

void TComboBoxEx::SetDropDownCount(int Value)
{
	CheckMutable();
	Detail::ValidateComboOption(Value, 1, 4096);
	if (DropDownCount_ == Value)
		return;
	DropDownCount_ = Value;
	ProjectDropDownCount(*this);
}

void TComboBoxEx::ProjectDropDownCount(TComponent& Owner)
{
	auto& C = static_cast<TComboBoxEx&>(Owner);
	if (const auto Window = C.ComboWindow())
		if (!SendMessageW(Window, CB_SETMINVISIBLE, C.DropDownCount_, 0))
			NativeError("Set combo drop-down count");
}

int TComboBoxEx::GetMaxLength() const
{
	GetContext().CheckThread();
	return MaxLength_;
}

void TComboBoxEx::SetMaxLength(int Value)
{
	CheckMutable();
	Detail::ValidateComboOption(Value, 0, INT_MAX);
	if (MaxLength_ == Value)
		return;
	MaxLength_ = Value;
	ProjectMaxLength(*this);
}

void TComboBoxEx::ProjectMaxLength(TComponent& Owner)
{
	auto& C = static_cast<TComboBoxEx&>(Owner);
	if (C.GetHandle() && C.GetStyle() == TComboBoxStyle::DropDown && SendMessageW(C.GetHandle(), CB_LIMITTEXT, C.MaxLength_, 0) == CB_ERR)
		NativeError("Set combo typing limit");
}

bool TComboBoxEx::GetDroppedDown() const
{
	GetContext().CheckThread();
	return GetHandle() && SendMessageW(ComboWindow(), CB_GETDROPPEDSTATE, 0, 0) != FALSE;
}

void TComboBoxEx::SetDroppedDown(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	DropDown_.Show(*this, ComboWindow(), Value);
}

TEvent<>& TComboBoxEx::GetOnSelectionChange() noexcept
{
	return SelectionChange_;
}

TEvent<>& TComboBoxEx::GetOnEditChange() noexcept
{
	return EditChange_;
}

void TComboBoxEx::SetItems(const TComboExItems& V)
{
	CheckMutable();
	const auto Index = State_->Index >= static_cast<int>(V.GetCount()) ? -1 : State_->Index;
	Detail::ValidateComboRows(V, Index, State_->Images.Get());
	State_->Items = V;
	State_->Index = Index;
	Detail::TPickerAccess::Project(*this);
}

void TComboBoxEx::SetItemIndex(int I)
{
	CheckMutable();
	if (I < -1 || (I >= 0 && static_cast<std::size_t>(I) >= State_->Items.GetCount()))
		throw std::out_of_range("Combo item index is out of range.");
	State_->Index = I;
	if (GetHandle())
		SendMessageW(GetHandle(), CB_SETCURSEL, I, 0);
}

void TComboBoxEx::SetStyle(TComboBoxStyle S)
{
	CheckMutable();
	if (S != TComboBoxStyle::DropDown && S != TComboBoxStyle::DropDownList)
		throw std::invalid_argument("Invalid image combo style.");
	if (S == State_->Style)
		return;
	State_->Style = S;
	if (HandleAllocated())
		RecreateHandle();
}

void TComboBoxEx::SetImages(TComponentRef<TImageList> R)
{
	CheckMutable();
	if (R.GetIdentity() && !R)
		throw std::invalid_argument("Image source expired.");
	if (R)
	{
		CheckRelationship(*R.Get());
		if (GetMode() != R.Get()->GetMode())
			throw std::invalid_argument("Image combo and image list require matching modes.");
	}
	if (R.GetIdentity() == State_->Images.GetIdentity())
		return;
	Detail::ValidateComboRows(State_->Items, State_->Index, R.Get());
	Detail::TImageMembershipWrite Change;
	Change.Bind(TComponentRef<TComboBoxEx>(*this), std::array{ State_->Images }, std::array{ R });
	Change.Publish();
	State_->Images = R;
	Detail::TPickerAccess::Project(*this);
}

std::wstring TComboBoxEx::GetEditText() const
{
	GetContext().CheckThread();
	if (GetHandle())
	{
		const auto Edit = reinterpret_cast<HWND>(SendMessageW(GetHandle(), CBEM_GETEDITCONTROL, 0, 0));
		if (Edit)
		{
			std::wstring S(GetWindowTextLengthW(Edit) + 1, wchar_t{});
			S.resize(GetWindowTextW(Edit, S.data(), static_cast<int>(S.size())));
			return S;
		}
	}
	return State_->Index < 0 ? std::wstring(GetCaption()) : State_->Items.Get(State_->Index).Caption;
}

void TComboBoxEx::PresentationChanged(const TPresentationChange& P)
{
	TWinControl::PresentationChanged(P);
	if ((P.Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
		ProjectDropDownWidth(*this);
	if (State_->Images && GetHandle() && (!State_->View || State_->View->GetDpi() != *GetWindowDpi()))
		Detail::TPickerAccess::Project(*this);
}

namespace Detail
{
	namespace
	{
		COMBOBOXEXITEMW ComboItemImages(const TComboExItem& Row, bool Images, std::span<const int> Overlays)
		{
			COMBOBOXEXITEMW Item{};
			Item.mask = CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_OVERLAY;
			Item.iImage = Images && Row.ImageIndex >= 0 ? Row.ImageIndex : I_IMAGENONE;
			Item.iSelectedImage = Images && Row.SelectedImageIndex >= 0 ? Row.SelectedImageIndex : Item.iImage;
			if (Images && Row.OverlayImageIndex >= 0)
				Item.iOverlay = static_cast<int>(std::ranges::find(Overlays, Row.OverlayImageIndex) - Overlays.begin()) + 1;
			return Item;
		}
	}

	void TPickerAccess::Project(TComboBoxEx& C)
	{
		const auto H = C.GetHandle();
		if (!H)
			return;
		auto& S = *C.State_;
		if (S.Updating)
			return;
		S.Updating = true;

		struct TEnd
		{
			bool& F;

			~TEnd()
			{
				F = false;
			}
		} End{ S.Updating };

		std::optional<TNativeImageView> View;
		std::vector<int> Overlays;

		struct TOverlay
		{
			HIMAGELIST H = nullptr;

			~TOverlay()
			{
				if (H)
					ImageList_Destroy(H);
			}
		} Overlay;

		const bool SameItems = S.Installed && S.Installed->GetValues().data() == S.Items.GetValues().data();
		const bool SameSlots = SameItems && S.View.has_value() == static_cast<bool>(S.Images);
		if (S.Images)
		{
			View.emplace(S.Images.Get()->AcquireNativeView(*C.GetWindowDpi()));
			if (SameSlots)
				Overlays = S.Overlays;
			else
			{
				for (const auto& Row : S.Items.GetValues())
				{
					if (Row.OverlayImageIndex >= 0 && std::ranges::find(Overlays, Row.OverlayImageIndex) == Overlays.end())
						Overlays.push_back(Row.OverlayImageIndex);
				}
			}
			if (!Overlays.empty())
			{
				Overlay.H = ImageList_Duplicate(View->GetHandle());
				if (!Overlay.H)
					NativeError("Duplicate combo overlay image list");
				for (std::size_t I = 0; I < Overlays.size(); ++I)
					if (!ImageList_SetOverlayImage(Overlay.H, Overlays[I], static_cast<int>(I) + 1))
						NativeError("Assign combo overlay image");
			}
		}
		const bool HadImages = S.View.has_value();
		const bool Rebuild = !S.Installed ||
			(!SameItems &&
				!std::ranges::equal(S.Items.GetValues(), S.Installed->GetValues(),
					[](const TComboExItem& A, const TComboExItem& B)
					{
						return A.Caption == B.Caption && A.Indent == B.Indent;
					}));
		SendMessageW(H, CBEM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(Overlay.H ? Overlay.H : View ? View->GetHandle() : nullptr));
		std::swap(S.OverlayView, Overlay.H);
		S.View = std::move(View);
		if (Rebuild)
			SendMessageW(H, CB_RESETCONTENT, 0, 0);
		if (!SameSlots)
		{
			int I = 0;
			for (const auto& Row : S.Items.GetValues())
			{
				auto Item = ComboItemImages(Row, S.View.has_value(), Overlays);
				Item.iItem = I++;
				if (Rebuild)
				{
					Item.mask |= CBEIF_TEXT | CBEIF_INDENT;
					Item.pszText = const_cast<wchar_t*>(Row.Caption.c_str());
					Item.iIndent = Row.Indent;
					if (SendMessageW(H, CBEM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&Item)) < 0)
						NativeError("Insert image combo item");
				}
				else
				{
					const auto Old = ComboItemImages(S.Installed->Get(Item.iItem), HadImages, S.Overlays);
					if (Old.iImage == Item.iImage)
						Item.mask &= ~CBEIF_IMAGE;
					if (Old.iSelectedImage == Item.iSelectedImage)
						Item.mask &= ~CBEIF_SELECTEDIMAGE;
					if (Old.iOverlay == Item.iOverlay)
						Item.mask &= ~CBEIF_OVERLAY;
					if (Item.mask && !SendMessageW(H, CBEM_SETITEMW, 0, reinterpret_cast<LPARAM>(&Item)))
						NativeError("Update image combo item");
				}
			}
			S.Installed = S.Items;
			S.Overlays = std::move(Overlays);
		}
		if (!Rebuild)
		{
			InvalidateRect(H, nullptr, FALSE);
			const auto Combo = reinterpret_cast<HWND>(SendMessageW(H, CBEM_GETCOMBOCONTROL, 0, 0));
			COMBOBOXINFO Info{ sizeof(Info) };
			if (GetComboBoxInfo(Combo, &Info))
			{
				InvalidateRect(Combo, nullptr, FALSE);
				if (Info.hwndList)
					InvalidateRect(Info.hwndList, nullptr, FALSE);
			}
			if (SendMessageW(H, CB_GETCURSEL, 0, 0) != S.Index)
				SendMessageW(H, CB_SETCURSEL, S.Index, 0);
			return;
		}
		SendMessageW(H, CB_SETCURSEL, S.Index, 0);
		if (S.Index < 0 && S.Style == TComboBoxStyle::DropDown)
		{
			const auto Edit = reinterpret_cast<HWND>(SendMessageW(H, CBEM_GETEDITCONTROL, 0, 0));
			SetWindowTextW(Edit, std::wstring(C.GetCaption()).c_str());
		}
		TComboBoxEx::ProjectDropDownCount(C);
		TComboBoxEx::ProjectDropDownWidth(C);
		TComboBoxEx::ProjectMaxLength(C);
	}

	void TPickerAccess::AssociateInput(TWinControl& C, HWND Combo, HWND Editor)
	{
		COMBOBOXINFO Info{ sizeof(Info) };
		GetComboBoxInfo(Combo ? Combo : C.GetHandle(), &Info);
		for (auto Child : { Combo, Editor, Info.hwndList })
			if (Child)
			{
				if (!SetWindowSubclass(Child, InputProc, 1, reinterpret_cast<DWORD_PTR>(&C)))
					NativeError("Associate selector input");
				TControlInputAccess::AddInputWindow(C, Child);
			}
	}
} // namespace Detail

void TCustomColorList::NativeHandleCreated()
{
	TWinControl::NativeHandleCreated();
	Detail::TPickerAccess::Project(*this);
}

void TColorBox::NativeHandleCreated()
{
	TCustomColorList::NativeHandleCreated();
	ProjectDropDownCount(*this);
	ProjectDropDownWidth(*this);
	Detail::TPickerAccess::AssociateInput(*this, nullptr, nullptr);
}

void TComboBoxEx::NativeHandleCreated()
{
	TWinControl::NativeHandleCreated();
	Detail::TPickerAccess::Project(*this);
	const auto Editor = reinterpret_cast<HWND>(SendMessageW(GetHandle(), CBEM_GETEDITCONTROL, 0, 0));
	Detail::TPickerAccess::AssociateInput(*this, ComboWindow(), Editor);
}

void TComboBoxEx::NativeHandleReleasing()
{
	ReleaseImages();
	TWinControl::NativeHandleReleasing();
}

void TComboBoxEx::ReleaseImages()
{
	if (GetHandle() && IsWindow(GetHandle()))
		SendMessageW(GetHandle(), CBEM_SETIMAGELIST, 0, 0);
	State_->View.reset();
	State_->Installed.reset();
	State_->Overlays.clear();
	if (State_->OverlayView)
		ImageList_Destroy(std::exchange(State_->OverlayView, nullptr));
}

void TComboBoxEx::ApplyCaption(const std::wstring& Value)
{
	if (State_->Style != TComboBoxStyle::DropDown)
		return;
	const bool Clear = State_->Index >= 0 && State_->Items.Get(State_->Index).Caption != Value;
	if (Clear)
		State_->Index = -1;
	if (!GetHandle())
		return;
	auto Edit = reinterpret_cast<HWND>(SendMessageW(GetHandle(), CBEM_GETEDITCONTROL, 0, 0));
	if (!Edit || (!Clear && GetEditText() == Value))
		return;
	const bool Previous = std::exchange(State_->Updating, true);
	if (Clear)
		SendMessageW(GetHandle(), CB_SETCURSEL, static_cast<WPARAM>(-1), 0);
	const auto Set = SetWindowTextW(Edit, Value.c_str());
	State_->Updating = Previous;
	if (!Set)
		NativeError("Set image combo text");
}

std::shared_ptr<Detail::TPreparedImageClient> TComboBoxEx::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(State_->Images))
		return {};

	struct TRemap final : Detail::TPreparedImageClient
	{
		TComponentRef<TComboBoxEx> Self;
		TComponentRef<TImageList> Source;
		TComboExItems Before, After;

		TRemap(TComboBoxEx& C, Detail::TImageSourceChange& Change)
			: Self(C)
			, Source(C.GetImages())
			, Before(C.GetItems())
		{
			if (!Change.Candidate.Remapping() && Change.Count(Source) >= Source.Get()->GetCount())
			{
				After = Before;
				return;
			}
			const auto V = Before.GetValues();
			std::vector<TComboExItem> Rows(V.begin(), V.end());
			for (auto& Row : Rows)
				for (auto* Slot : { &Row.ImageIndex, &Row.SelectedImageIndex, &Row.OverlayImageIndex })
				{
					*Slot = Change.Map(Source, *Slot);
					if (*Slot >= 0 && static_cast<std::size_t>(*Slot) >= Change.Count(Source))
						*Slot = -1;
				}
			After = TComboExItems(Rows);
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Lists;
		}

		bool IsCurrent() const override
		{
			return Self && Self.Get()->GetImages().GetIdentity() == Source.GetIdentity() && Self.Get()->GetItems() == Before;
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
			Self.Get()->State_->Items = After;
		}

		void Complete() override
		{
			if (Self)
				Detail::TPickerAccess::Project(*Self.Get());
		}
	};

	return std::make_shared<TRemap>(*this, Change);
}

namespace Detail
{
	LRESULT CALLBACK TPickerAccess::InputProc(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& C = *reinterpret_cast<TWinControl*>(Data);
		const auto Session = C.Session_;
		try
		{
			TDispatchScope Dispatch(C.GetContext());
			const TComponentRef<TWinControl> Self(C);
			if (M == WM_NCDESTROY)
			{
				TControlInputAccess::RemoveInputWindow(C, H);
				RemoveWindowSubclass(H, InputProc, Id);
				return DefSubclassProc(H, M, W, L);
			}
			if (C.GetMode() == TCreationMode::Design)
			{
				if (M == WM_NCHITTEST)
					return HTTRANSPARENT;
				if (WidgetUserInput(M))
					return 0;
			}
			if (!TFormAccess::PrepareInput(C, H, M, W, L) || (WidgetUserInput(M) && !TFormAccess::Input(C)))
				return 0;
			if (TControlInputAccess::SharedPointer(C, H, M, W, L))
				return TRUE;
			if (!Self)
				return 0;
			TControlInputFrame Input(C, H, M, W, L);
			if (!Input.Before(W) || !Self)
				return 0;
			auto Result = DefSubclassProc(H, M, W, L);
			Input.After();
			return Result;
		}
		catch (...)
		{
			Session->Report(std::current_exception());
			return 0;
		}
	}

} // namespace Detail

bool TComboBoxEx::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && !State_->Updating)
	{
		const auto Code = HIWORD(WParam);
		Result = 0;
		const auto Window = GetHandle();
		const TComponentRef<TComboBoxEx> Self(*this);
		if (DropDown_.Notify(*this, Code))
		{
			if (Code != CBN_DROPDOWN || !Self || GetHandle() != Window)
				return true;
			const auto Combo = ComboWindow();
			RECT Closed{};
			if (!GetWindowRect(Combo, &Closed))
				NativeError("Read image combo bounds");
			const auto Rows = std::clamp(static_cast<int>(GetItems().GetCount()), 1, DropDownCount_);
			const int ItemHeight = static_cast<int>(SendMessageW(Combo, CB_GETITEMHEIGHT, 0, 0));
			const int Border = GetSystemMetricsForDpi(SM_CYBORDER, GetDpiForWindow(Combo));
			// The native combo takes the field and the dropdown together as its requested height.
			if (!SetWindowPos(Combo, nullptr, 0, 0, Closed.right - Closed.left, Closed.bottom - Closed.top + Rows * ItemHeight + 2 * Border,
					SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE))
				NativeError("Size image combo dropdown");
			ProjectDropDownWidth(*this);
			return true;
		}
		if (Code == CBN_SELCHANGE)
		{
			const auto Index = static_cast<int>(SendMessageW(GetHandle(), CB_GETCURSEL, 0, 0));
			if (State_->Index == Index)
				return true;
			State_->Index = Index;
			Detail::ApplicationCallback(
				[&]
				{
					SelectionChange_.Invoke();
				});
			return true;
		}
		if (Code == CBN_EDITCHANGE)
		{
			// Selecting a row also writes the edit before CBN_SELCHANGE. Only a free edit owns the caption.
			const auto Index = SendMessageW(GetHandle(), CB_GETCURSEL, 0, 0);
			const auto Text = GetEditText();
			if (Index >= 0 && Text == State_->Items.Get(static_cast<std::size_t>(Index)).Caption)
				return true;
			State_->Index = -1;
			SetCaption(Text);
			Detail::ApplicationCallback(
				[&]
				{
					EditChange_.Invoke();
				});
			return true;
		}
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}
