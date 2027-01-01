namespace Detail
{
	struct TPaletteOptions
	{
		bool Standard = true, Extended = true, System = true, Chooser = false;
		TStringList Custom;
		TColorValue Selected = TRgbColor{};
		bool operator==(const TPaletteOptions&) const = default;
	};

	struct TPaletteEntry
	{
		std::wstring Name;
		TColorValue Value;
	};

	std::vector<TPaletteEntry> PaletteEntries(const TPaletteOptions& P, TRgbColor Custom)
	{
		static constexpr std::pair<const wchar_t*, unsigned> Colors[]{ { L"Black", 0x000000 }, { L"Maroon", 0x800000 }, { L"Green", 0x008000 },
			{ L"Olive", 0x808000 }, { L"Navy", 0x000080 }, { L"Purple", 0x800080 }, { L"Teal", 0x008080 }, { L"Gray", 0x808080 },
			{ L"Silver", 0xc0c0c0 }, { L"Red", 0xff0000 }, { L"Lime", 0x00ff00 }, { L"Yellow", 0xffff00 }, { L"Blue", 0x0000ff },
			{ L"Fuchsia", 0xff00ff }, { L"Aqua", 0x00ffff }, { L"White", 0xffffff }, { L"Money green", 0xc0dcc0 }, { L"Sky blue", 0xa6caf0 },
			{ L"Cream", 0xfffbf0 }, { L"Medium gray", 0xa0a0a4 } };
		std::vector<TPaletteEntry> Rows;
		if (P.Chooser)
			Rows.push_back({ L"Custom…", Custom });
		for (std::size_t I = 0; I < std::size(Colors); ++I)
			if (I < 16 ? P.Standard : P.Extended)
			{
				const auto [Name, Bits] = Colors[I];
				Rows.push_back({ Name, TRgbColor{ BYTE(Bits >> 16), BYTE(Bits >> 8), BYTE(Bits) } });
			}
		if (P.System)
			for (const auto& Role : ColorRoleChoices)
				Rows.push_back({ std::wstring(Role.Label), Role.Value });
		for (const auto& Line : P.Custom.GetValues())
		{
			const auto Sep = Line.rfind(L'=');
			const auto Color = Sep == Line.npos ? std::nullopt : ColorHexInput(std::wstring_view(Line).substr(Sep + 1));
			if (!Sep || !Color || Line.find_first_of(L"\r\n") != Line.npos || Line.find(wchar_t{}) != Line.npos)
				throw std::invalid_argument("A custom palette entry requires a name followed by =#RRGGBB.");
			Rows.push_back({ Line.substr(0, Sep), *Color });
		}
		return Rows;
	}

	COLORREF SwatchColor(const TColorValue& V)
	{
		if (const auto* R = std::get_if<TRgbColor>(&V))
			return RGB(R->Red, R->Green, R->Blue);
		if (const auto* S = std::get_if<TSystemColor>(&V))
			return ::Dcl::SystemColor(NativeSystemColorIndex(*S));
		return ::Dcl::SystemColor(COLOR_WINDOW);
	}
} // namespace Detail

struct TCustomColorList::TState
{
	Detail::TPaletteOptions Options;
	TRgbColor LastCustom{};
	std::vector<Detail::TPaletteEntry> Rows;
	bool List, Updating = false;

	explicit TState(bool L)
		: Rows(Detail::PaletteEntries(Options, LastCustom))
		, List(L)
	{
	}
};

namespace Detail
{
	struct TPickerAccess
	{
		struct TPaletteWrite;
		struct TItemsWrite;
		struct TImagesWrite;
		struct TStyleWrite;
		static void AssociateInput(TWinControl&, HWND Combo, HWND Editor);
		static LRESULT CALLBACK InputProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

		static void Project(TComboBoxEx&);

		static void Select(TCustomColorList& C)
		{
			auto& S = *C.State_;
			auto& O = S.Options;
			int Index = -1;
			for (std::size_t I = O.Chooser; I < S.Rows.size(); ++I)
				if (S.Rows[I].Value == O.Selected)
				{
					Index = static_cast<int>(I);
					break;
				}
			if (Index < 0 && O.Chooser)
			{
				Index = 0;
				S.Rows[0].Value = O.Selected;
				const auto R = SwatchColor(O.Selected);
				S.LastCustom = { GetRValue(R), GetGValue(R), GetBValue(R) };
			}
			if (const auto H = C.GetHandle())
			{
				SendMessageW(H, S.List ? LB_SETCURSEL : CB_SETCURSEL, Index, 0);
				InvalidateRect(H, nullptr, TRUE);
			}
		}

		static void Project(TCustomColorList& C)
		{
			auto& S = *C.State_;
			if (const auto H = C.GetHandle())
			{
				S.Updating = true;

				struct TEnd
				{
					bool& Flag;

					~TEnd()
					{
						Flag = false;
					}
				} End{ S.Updating };

				SendMessageW(H, S.List ? LB_RESETCONTENT : CB_RESETCONTENT, 0, 0);
				for (const auto& Row : S.Rows)
					if (SendMessageW(H, S.List ? LB_ADDSTRING : CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Row.Name.c_str())) < 0)
						NativeError("Populate color selector");
				Height(C);
			}
			Select(C);
		}

		static void Height(TCustomColorList& C)
		{
			const auto H = C.GetHandle();
			if (!H)
				return;
			LOGFONTW F{};
			const auto Font = reinterpret_cast<HFONT>(SendMessageW(H, WM_GETFONT, 0, 0));
			if (Font)
				GetObjectW(Font, sizeof(F), &F);
			const int Ht = (std::max)(MulDiv(18, GetDpiForWindow(H), 96), static_cast<int>(std::abs(F.lfHeight)) + 4);
			SendMessageW(H, C.State_->List ? LB_SETITEMHEIGHT : CB_SETITEMHEIGHT, 0, Ht);
			if (!C.State_->List)
				SendMessageW(H, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), Ht);
		}

		static void Set(TCustomColorList& C, TPaletteOptions O)
		{
			C.CheckMutable();
			auto& S = *C.State_;
			auto Rows = PaletteEntries(O, S.LastCustom);
			S.Options = std::move(O);
			S.Rows.swap(Rows);
			Project(C);
		}

		static void Choose(TCustomColorList& C)
		{
			const TComponentRef<TCustomColorList> Self(C);
			const auto Result = ChooseNativeRgb(*TFormAccess::Physical(C), C.State_->LastCustom);
			if (!Self)
				return;
			if (Result && C.State_->Options.Chooser)
			{
				C.State_->LastCustom = *Result;
				C.State_->Rows[0].Value = *Result;
				C.SetSelected(*Result);
			}
			else
				Select(C);
		}

		static void Draw(TCustomColorList& C, const DRAWITEMSTRUCT& D)
		{
			const auto& S = *C.State_;
			const bool Highlight = (D.itemState & ODS_SELECTED) != 0;
			const auto DC = D.hDC;
			RECT R = D.rcItem;
			const auto Cell =
				!Highlight && (D.itemState & ODS_COMBOBOXEDIT) && TControlAccess::IsCellEditor(C) ? TNativeContentAccess::View(C) : nullptr;
			FillRect(DC, &R, Cell ? Cell->Background->GetHandle() : ::Dcl::SystemColorBrush(Highlight ? COLOR_HIGHLIGHT : COLOR_WINDOW));
			if (D.itemID < S.Rows.size())
			{
				const auto& Item = S.Rows[D.itemID];
				RECT Chip = R;
				InflateRect(&Chip, -2, -2);
				Chip.right = (std::min)(Chip.right, Chip.left + R.bottom - R.top + 2);
				const int Saved = SaveDC(DC);
				SetDCBrushColor(DC, SwatchColor(Item.Value));
				FillRect(DC, &Chip, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
				FrameRect(DC, &Chip, ::Dcl::SystemColorBrush(Highlight ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
				R.left = Chip.right + 4;
				SetBkMode(DC, TRANSPARENT);
				SetTextColor(DC,
					Cell ? Cell->Text->GetProjection().Color
						 : ::Dcl::SystemColor(D.itemState & ODS_DISABLED ? COLOR_GRAYTEXT
								   : Highlight                           ? COLOR_HIGHLIGHTTEXT
																		 : COLOR_WINDOWTEXT));
				DrawTextW(DC, Item.Name.c_str(), -1, &R, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
				RestoreDC(DC, Saved);
			}
			if (D.itemState & ODS_FOCUS)
				DrawFocusRect(DC, &D.rcItem);
		}
	};
} // namespace Detail

TCustomColorList::TCustomColorList(TConstructionKey K, bool L)
	: TWinControl(K, L ? TNativeKind::ColorListBox : TNativeKind::ColorBox, TConstructionModes::RuntimeAndDesign)
	, State_(std::make_unique<TState>(L))
	, OnChange_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 150, L ? 110 : 24 });
}

TCustomColorList::~TCustomColorList() noexcept = default;

bool TCustomColorList::IsList() const noexcept
{
	return State_->List;
}

TColorBox::TColorBox(TConstructionKey K)
	: TCustomColorList(K, false)
	, DropDown_(*this)
{
}

int TColorBox::GetDropDownWidth() const
{
	GetContext().CheckThread();
	return DropDownWidth_;
}

void TColorBox::SetDropDownWidth(int Value)
{
	CheckMutable();
	Detail::ValidateComboOption(Value, 0, 32767);
	if (DropDownWidth_ == Value)
		return;
	DropDownWidth_ = Value;
	ProjectDropDownWidth(*this);
}

void TColorBox::ProjectDropDownWidth(TComponent& Owner)
{
	auto& C = static_cast<TColorBox&>(Owner);
	if (const auto Window = C.GetHandle())
		Detail::SetComboWidth(Window, C.DropDownWidth_, *C.GetWindowDpi());
}

int TColorBox::GetDropDownCount() const
{
	GetContext().CheckThread();
	return DropDownCount_;
}

void TColorBox::SetDropDownCount(int Value)
{
	CheckMutable();
	Detail::ValidateComboOption(Value, 1, 4096);
	if (DropDownCount_ == Value)
		return;
	DropDownCount_ = Value;
	ProjectDropDownCount(*this);
}

void TColorBox::ProjectDropDownCount(TComponent& Owner)
{
	auto& C = static_cast<TColorBox&>(Owner);
	if (const auto Window = C.GetHandle())
		if (!SendMessageW(Window, CB_SETMINVISIBLE, C.DropDownCount_, 0))
			NativeError("Set combo drop-down count");
}

void TColorBox::PresentationChanged(const TPresentationChange& Change)
{
	TCustomColorList::PresentationChanged(Change);
	if ((Change.Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
		ProjectDropDownWidth(*this);
}

bool TColorBox::GetDroppedDown() const
{
	GetContext().CheckThread();
	return GetHandle() && SendMessageW(GetHandle(), CB_GETDROPPEDSTATE, 0, 0) != FALSE;
}

void TColorBox::SetDroppedDown(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	DropDown_.Show(*this, GetHandle(), Value);
}

bool TColorBox::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && HIWORD(WParam) == CBN_DROPDOWN)
		ProjectDropDownWidth(*this);
	if (Message == WM_COMMAND && DropDown_.Notify(*this, HIWORD(WParam)))
	{
		Result = 0;
		return true;
	}
	return TCustomColorList::ReflectedMessage(Message, WParam, LParam, Result);
}

TColorListBox::TColorListBox(TConstructionKey K)
	: TCustomColorList(K, true)
{
}

void TCustomColorList::PresentationChanged(const TPresentationChange& P)
{
	TWinControl::PresentationChanged(P);
	if (GetHandle())
	{
		Detail::TPickerAccess::Height(*this);
		InvalidateRect(GetHandle(), nullptr, TRUE);
	}
}

TColorValue TCustomColorList::GetSelected() const
{
	GetContext().CheckThread();
	if (State_->List && GetHandle() && GetCapture() == GetHandle() && !State_->Updating)
	{
		const auto I = SendMessageW(GetHandle(), LB_GETCURSEL, 0, 0);
		if (I >= 0 && static_cast<std::size_t>(I) < State_->Rows.size() && (I || !State_->Options.Chooser))
			return State_->Rows[I].Value;
	}
	return State_->Options.Selected;
}

void TCustomColorList::SetSelected(const TColorValue& V)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::ValidateColorValue(V);
	const bool Changed = State_->Options.Selected != V;
	State_->Options.Selected = V;
	Detail::TPickerAccess::Select(*this);
	if (Changed && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				OnChange_.Invoke();
			});
}

TEvent<>& TCustomColorList::GetOnChange() noexcept
{
	return OnChange_;
}

std::size_t TCustomColorList::GetColorCount() const
{
	GetContext().CheckThread();
	return State_->Rows.size();
}

TColorValue TCustomColorList::GetColor(std::size_t I) const
{
	GetContext().CheckThread();
	return State_->Rows.at(I).Value;
}

std::wstring_view TCustomColorList::GetColorName(std::size_t I) const
{
	GetContext().CheckThread();
	return State_->Rows.at(I).Name;
}

bool TCustomColorList::GetStandardColors() const
{
	GetContext().CheckThread();
	return State_->Options.Standard;
}

void TCustomColorList::SetStandardColors(bool V)
{
	auto Options = State_->Options;
	Options.Standard = V;
	Detail::TPickerAccess::Set(*this, std::move(Options));
}

bool TCustomColorList::GetExtendedColors() const
{
	GetContext().CheckThread();
	return State_->Options.Extended;
}

void TCustomColorList::SetExtendedColors(bool V)
{
	auto Options = State_->Options;
	Options.Extended = V;
	Detail::TPickerAccess::Set(*this, std::move(Options));
}

bool TCustomColorList::GetSystemColors() const
{
	GetContext().CheckThread();
	return State_->Options.System;
}

void TCustomColorList::SetSystemColors(bool V)
{
	auto Options = State_->Options;
	Options.System = V;
	Detail::TPickerAccess::Set(*this, std::move(Options));
}

bool TCustomColorList::GetShowCustomColor() const
{
	GetContext().CheckThread();
	return State_->Options.Chooser;
}

void TCustomColorList::SetShowCustomColor(bool V)
{
	auto Options = State_->Options;
	Options.Chooser = V;
	Detail::TPickerAccess::Set(*this, std::move(Options));
}

const TStringList& TCustomColorList::GetCustomColors() const
{
	GetContext().CheckThread();
	return State_->Options.Custom;
}

void TCustomColorList::SetCustomColors(const TStringList& V)
{
	auto Options = State_->Options;
	Options.Custom = V;
	Detail::TPickerAccess::Set(*this, std::move(Options));
}

bool TColorListBox::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (((Message == WM_GETDLGCODE && LParam && reinterpret_cast<const MSG*>(LParam)->wParam == VK_RETURN) ||
			(Message == WM_CHAR && WParam == VK_RETURN)) &&
		IsApplicationReady() && GetShowCustomColor() && SendMessageW(GetHandle(), LB_GETCURSEL, 0, 0) == 0)
	{
		if (Message == WM_GETDLGCODE)
			Result = DefSubclassProc(GetHandle(), Message, WParam, LParam) | DLGC_WANTMESSAGE;
		else
		{
			Detail::TPickerAccess::Choose(*this);
			Result = 0;
		}
		return true;
	}
	return TCustomColorList::NativeMessage(Message, WParam, LParam, Result);
}

bool TCustomColorList::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_DRAWITEM)
	{
		Detail::TPickerAccess::Draw(*this, *reinterpret_cast<const DRAWITEMSTRUCT*>(LParam));
		Result = TRUE;
		return true;
	}
	return TWinControl::ReflectedQuery(Message, WParam, LParam, Result);
}

bool TCustomColorList::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && !State_->Updating)
	{
		const auto Code = HIWORD(WParam);
		Result = 0;
		auto& S = *State_;
		const auto I = SendMessageW(GetHandle(), S.List ? LB_GETCURSEL : CB_GETCURSEL, 0, 0);
		if (I < 0 || static_cast<std::size_t>(I) >= S.Rows.size())
			return false;
		if (I == 0 && S.Options.Chooser)
		{
			if (Code == (S.List ? LBN_DBLCLK : CBN_SELENDOK))
			{
				Detail::TPickerAccess::Choose(*this);
				return true;
			}
		}
		else if (Code == (S.List ? LBN_SELCHANGE : CBN_SELCHANGE))
		{
			SetSelected(S.Rows[I].Value);
			return true;
		}
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}
