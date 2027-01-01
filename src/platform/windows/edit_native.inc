namespace Detail
{
	void TEditAccess::Project(TCustomEditBox& C, std::wstring_view Value)
	{
		auto& P = *C.Parts_;
		if (!P.Editor || C.GetEditText() == Value)
			return;
		const std::wstring Text(Value);
		const auto Previous = P.Updating++;
		const auto Written = WriteEditText(P.Editor, Text.c_str());
		P.Updating = Previous;
		if (!Written)
			NativeError("Set edit text");
	}

	void TEditAccess::Font(TCustomEditBox& C, WPARAM Font)
	{
		const auto& P = *C.Parts_;
		const auto SetFont = [&]
		{
			SendMessageW(P.Editor, WM_SETFONT, Font, TRUE);
		};
		if (auto* Path = TComponentAccess::As<TPathEdit>(&C); Path && Path->Completion_)
			Path->Completion_->TrackPopup(SetFont);
		else if (P.Editor)
			SetFont();
		for (const HWND Child : { P.Left, P.Right, P.Label, P.Spin })
			if (Child)
				SendMessageW(Child, WM_SETFONT, Font, TRUE);
	}

	namespace
	{
		void PlaceEditPart(HWND Window, int X, int Y, int Width, int Height, UINT Flags = 0)
		{
			SetWindowPos(Window, nullptr, X, Y, std::max(0, Width), std::max(0, Height), SWP_NOACTIVATE | SWP_NOZORDER | Flags);
		}
	} // namespace

	void TEditAccess::Layout(TCustomEditBox& C, UINT EditorFlags)
	{
		auto& P = *C.Parts_;
		if (!P.Editor)
			return;
		RECT R{};
		GetClientRect(C.GetHandle(), &R);
		C.ArrangeEditParts(R, GetDpiForWindow(P.Editor));
		PlaceEditPart(P.Editor, R.left, R.top, R.right - R.left, R.bottom - R.top, EditorFlags);
	}

	HWND TEditAccess::Child(TCustomEditBox& C, const wchar_t* Class, DWORD Style, DWORD Ex, int Id)
	{
		HWND W = CreateWindowExW(Ex, Class, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | Style, 0, 0, 0, 0, C.GetHandle(),
			reinterpret_cast<HMENU>(static_cast<INT_PTR>(Id)), GetModuleHandleW(nullptr), nullptr);
		if (!W)
			NativeError("Create edit part");
		if (!SetWindowSubclass(W, ChildProc, 1, reinterpret_cast<DWORD_PTR>(&C)))
			NativeError("Subclass edit part");
		if (DarkModeEnabled())
			ApplyWindowColorMode(W);
		TControlInputAccess::AddInputWindow(C, W);
		return W;
	}

	void TEditAccess::CreateButtons(TCustomEditBox& C)
	{
		auto& P = *C.Parts_;
		P.Left = Child(C, L"BUTTON", BS_PUSHBUTTON, 0, 3);
		P.Right = Child(C, L"BUTTON", BS_PUSHBUTTON, 0, 4);
	}

	void TEditAccess::CreateSpin(TCustomEditBox& C)
	{
		auto& P = *C.Parts_;
		P.Spin = Child(C, UPDOWN_CLASSW, UDS_NOTHOUSANDS, 0, 5);
		SendMessageW(P.Spin, UDM_SETRANGE32, 0, 100);
		SendMessageW(P.Spin, UDM_SETPOS32, 0, 50);
	}

	void TEditAccess::Release(TCustomEditBox& C)
	{
		auto& P = *C.Parts_;
		for (const HWND Child : { P.Editor, P.Label, P.Left, P.Right, P.Spin })
			if (Child)
			{
				RemoveWindowSubclass(Child, ChildProc, 1);
				TControlInputAccess::RemoveInputWindow(C, Child);
			}
		P = {};
	}

	bool TEditAccess::Ready(TCustomEditBox& C)
	{
		return C.Parts_->Editor && C.GetMode() != TCreationMode::Design && C.IsApplicationReady() && !C.Suppressed_;
	}

	bool TEditAccess::TextChanged(TCustomEditBox& C, UINT M, WPARAM W, LPARAM L)
	{
		return M == WM_COMMAND && HIWORD(W) == EN_CHANGE && reinterpret_cast<HWND>(L) == C.Parts_->Editor && !C.Parts_->Updating && Ready(C);
	}

	void TEditAccess::Change(TCustomEditBox& C)
	{
		ApplicationCallback(
			[&]
			{
				C.OnChange_.Invoke();
			});
	}

	int TEditAccess::ButtonClick(TCustomEditBox& C, UINT M, WPARAM W, LPARAM L)
	{
		if (M != WM_COMMAND || HIWORD(W) != BN_CLICKED || !L || C.Parts_->Updating || !Ready(C))
			return 0;
		const auto Source = reinterpret_cast<HWND>(L);
		if (Source == C.Parts_->Left)
			return -1;
		return Source == C.Parts_->Right ? 1 : 0;
	}

	std::optional<int> TEditAccess::SpinDelta(TCustomEditBox& C, UINT M, LPARAM L)
	{
		if (M != WM_NOTIFY || !L || !Ready(C))
			return {};
		const auto& N = *reinterpret_cast<const NMHDR*>(L);
		if (N.hwndFrom != C.Parts_->Spin || N.code != UDN_DELTAPOS)
			return {};
		return reinterpret_cast<const NMUPDOWN*>(L)->iDelta;
	}

	bool TEditAccess::Message(TCustomEditBox& C, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
	{
		auto& P = *C.Parts_;
		if (!P.Editor)
			return false;
		if (M == WM_SETFONT)
		{
			Font(C, W);
			C.RefreshParts();
			return false;
		}
		// The label shows the background behind the editor, as a label placed on the parent would.
		if (M == WM_CTLCOLORSTATIC && reinterpret_cast<HWND>(L) == P.Label)
		{
			const auto Dc = reinterpret_cast<HDC>(W);
			if (const auto Hr = DrawThemeParentBackground(P.Label, Dc, nullptr); FAILED(Hr))
				throw std::system_error(Hr, std::system_category(), "DrawThemeParentBackground");
			SetBkMode(Dc, TRANSPARENT);
			::SetTextColor(Dc, ::Dcl::SystemColor(C.GetEnabled() ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
			Result = reinterpret_cast<LRESULT>(GetStockObject(HOLLOW_BRUSH));
			return true;
		}
		if (P.Updating && M == WM_COMMAND && HIWORD(W) == EN_CHANGE && reinterpret_cast<HWND>(L) == P.Editor)
			++P.ProjectedTextRevision;
		if (!Ready(C))
			return false;
		if (M == WM_SETFOCUS)
		{
			SetFocus(P.Editor);
			Result = 0;
			return true;
		}
		if ((!P.Spin || TControlAccess::IsCellEditor(C)) && TextChanged(C, M, W, L))
		{
			const TComponentRef<TCustomEditBox> Self(C);
			// Numeric drafts are observed as typed and parsed separately when the host reads them.
			if (!P.Spin)
				C.CommitText(C.GetEditText());
			if (Self)
				Change(C);
			Result = 0;
			return true;
		}
		return false;
	}

	bool ApplyMaskInput(const TMaskPattern& Pattern, HWND H, UINT M, WPARAM W, LPARAM L, TEditCharCase InputCase = TEditCharCase::Normal)
	{
		if (M == WM_IME_CHAR)
			M = WM_CHAR;
		if (M == WM_IME_COMPOSITION && (L & GCS_RESULTSTR))
		{
			const auto Ime = ImmGetContext(H);
			if (!Ime)
				return false;

			struct TImeContext
			{
				HWND Window;
				HIMC Context;

				~TImeContext()
				{
					ImmReleaseContext(Window, Context);
				}
			} Release{ H, Ime };

			const auto Length = ImmGetCompositionStringW(Ime, GCS_RESULTSTR, nullptr, 0);
			if (Length < 0)
				return false;
			std::wstring Result(static_cast<std::size_t>(Length) / sizeof(wchar_t), wchar_t{});
			if (Length && ImmGetCompositionStringW(Ime, GCS_RESULTSTR, Result.data(), Length) != Length)
				return false;
			return ApplyMaskInput(Pattern, H, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Result.c_str()), InputCase);
		}
		const bool Backspace = M == WM_CHAR && W == VK_BACK;
		const bool Delete = M == WM_KEYDOWN && W == VK_DELETE;
		if (!(Backspace || Delete || M == WM_CLEAR || M == WM_CUT || M == WM_PASTE || M == EM_REPLACESEL || (M == WM_CHAR && W >= L' ')))
			return false;
		DWORD First = 0, Last = 0;
		SendMessageW(H, EM_GETSEL, reinterpret_cast<WPARAM>(&First), reinterpret_cast<LPARAM>(&Last));
		std::wstring Original(static_cast<std::size_t>(GetWindowTextLengthW(H)) + 1, L'\0');
		Original.resize(GetWindowTextW(H, Original.data(), static_cast<int>(Original.size())));
		auto Text = Original;
		if (!Pattern.AcceptDisplay(Text))
			return false;
		auto Start = (std::min)(static_cast<std::size_t>(First), Text.size());
		auto End = (std::min)(static_cast<std::size_t>(Last), Text.size());
		if (M == WM_CUT && Start != End)
			SendMessageW(H, WM_COPY, 0, 0);
		if (Start == End && Backspace && Start)
		{
			Start = Pattern.Position(Start, true);
		}
		if (Start == End && Delete)
		{
			Start = Pattern.Position(Start);
			End = (std::min)(Start + 1, Text.size());
		}
		Pattern.Clear(Text, Start, End, Pattern.Prompt());
		std::wstring Input;
		if (M == WM_CHAR && !Backspace)
			Input = static_cast<wchar_t>(W);
		else if (M == EM_REPLACESEL && L)
			Input = reinterpret_cast<const wchar_t*>(L);
		else if (M == WM_PASTE)
		{
			if (!OpenClipboard(H))
				return true;

			struct TCloseClipboard
			{
				~TCloseClipboard()
				{
					CloseClipboard();
				}
			} Close;

			const auto Data = GetClipboardData(CF_UNICODETEXT);
			if (!Data)
				return true;
			const auto* String = static_cast<const wchar_t*>(GlobalLock(Data));
			if (!String)
				return true;

			struct TUnlock
			{
				HANDLE Data;

				~TUnlock()
				{
					GlobalUnlock(Data);
				}
			} Unlock{ Data };

			Input = String;
		}
		if (!Pattern.Insert(Text, Start, Input, Pattern.Prompt(), true, InputCase))
			return true;
		if (Text == Original)
			return true;
		const auto Caret = Pattern.Position(Start);
		SendMessageW(H, EM_SETSEL, 0, -1);
		DefSubclassProc(H, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Text.c_str()));
		if (IsWindow(H))
		{
			SendMessageW(H, EM_SETSEL, Caret, Caret);
		}
		return true;
	}

	namespace
	{
		struct TInplaceMask
		{
			TMaskPattern Pattern;
			std::shared_ptr<TNativeSession> Session;
		};

		LRESULT CALLBACK InplaceMaskProc(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto* State = reinterpret_cast<TInplaceMask*>(Data);
			if (M == WM_NCDESTROY)
			{
				RemoveWindowSubclass(H, InplaceMaskProc, Id);
				delete State;
				return DefSubclassProc(H, M, W, L);
			}
			auto Session = State->Session;
			try
			{
				if (ApplyMaskInput(State->Pattern, H, M, W, L))
					return 0;
			}
			catch (...)
			{
				if (!TCallbackFailureScope::Capture(std::current_exception()))
					Session->Report(std::current_exception());
				return 0;
			}
			return DefSubclassProc(H, M, W, L);
		}
	} // namespace

	void InstallInplaceMask(TWinControl& Owner, HWND W, const TMaskPattern& Mask)
	{
		auto State = std::make_unique<TInplaceMask>(TInplaceMask{ Mask, ExistingSession(Owner.GetContext()) });
		if (!SetWindowSubclass(W, InplaceMaskProc, 1, reinterpret_cast<DWORD_PTR>(State.get())))
			NativeError("Subclass masked grid editor");
		State.release();
	}

	LRESULT CALLBACK TEditAccess::ChildProc(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& C = *reinterpret_cast<TCustomEditBox*>(Data);
		const auto Session = C.Session_;
		try
		{
			TDispatchScope Dispatch(C.GetContext());
			if (M == WM_NCDESTROY)
			{
				auto& P = *C.Parts_;
				for (auto Slot : { &P.Editor, &P.Label, &P.Left, &P.Right, &P.Spin })
					if (*Slot == H)
						*Slot = nullptr;
				TControlInputAccess::RemoveInputWindow(C, H);
				RemoveWindowSubclass(H, ChildProc, 1);
				return DefSubclassProc(H, M, W, L);
			}
			if (C.GetMode() == TCreationMode::Design)
			{
				if (M == WM_NCHITTEST)
					return HTTRANSPARENT;
				if (WidgetUserInput(M))
					return 0;
			}
			if (!TFormAccess::PrepareInput(C, H, M, W, L))
				return 0;
			if (WidgetUserInput(M) && (!TCollectionAccess::InputActive(C) || !TFormAccess::Input(C)))
				return 0;
			return C.EditPartProcedure(H, M, W, L);
		}
		catch (...)
		{
			if (!TCallbackFailureScope::Capture(std::current_exception()))
				Session->Report(std::current_exception());
			return 0;
		}
	}
} // namespace Detail

void Detail::TEditAccess::UseEditFrame(TWinControl& Control)
{
	Control.NativeState_->Edge = TNativeControlState::TEdge::Edit;
}

bool TIPAddress::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && (HIWORD(WParam) == EN_SETFOCUS || HIWORD(WParam) == EN_KILLFOCUS))
		RedrawWindow(GetHandle(), nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_NOCHILDREN);
	if (Detail::AddressFieldMessage(GetHandle(), ReadOnly_, Message, WParam, LParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

void TIPAddress::NativeHandleCreated()
{
	TWinControl::NativeHandleCreated();
	Detail::TEditAccess::UseEditFrame(*this);
	Project(*this);
	if (ReadOnly_)
		ProjectReadOnly(*this);
}

void THotKey::NativeHandleCreated()
{
	TWinControl::NativeHandleCreated();
	Detail::TEditAccess::UseEditFrame(*this);
	Detail::TEditAccess::ProjectHotKey(*this);
}

void TCustomEditBox::NativeHandleCreated()
{
	TWinControl::NativeHandleCreated();
	using Access = Detail::TEditAccess;
	Parts_->Editor = Access::Child(
		*this, L"EDIT", ES_AUTOHSCROLL | (GetReadOnly() ? ES_READONLY : 0), Detail::TControlAccess::IsCellEditor(*this) ? 0 : WS_EX_CLIENTEDGE, 1);
	CreateEditParts();
	Access::Font(*this, SendMessageW(GetHandle(), WM_GETFONT, 0, 0));
	Access::ProjectTextHint(*this);
	ProjectInput(*this);
	RefreshParts();
	RefreshText();
}

void TCustomEditBox::NativeHandleReleasing()
{
	Detail::TEditAccess::Release(*this);
	TWinControl::NativeHandleReleasing();
}

void TCustomEditBox::NativeHandleDestroyed()
{
	Detail::TEditAccess::Release(*this);
	TWinControl::NativeHandleDestroyed();
}

LRESULT TCustomEditBox::EditPartProcedure(HWND H, UINT M, WPARAM W, LPARAM L)
{
	const TComponentRef<TCustomEditBox> Self(*this);
	if (Detail::TControlInputAccess::SharedPointer(*this, H, M, W, L))
		return TRUE;
	if (!Self)
		return 0;
	Detail::TControlInputFrame Input(*this, H, M, W, L);
	if (!Input.Before(W) || !Self)
		return 0;
	std::optional<Detail::TPopupAccess::TRequest> Request;
	if (M == WM_CONTEXTMENU && Request.emplace().Message(*this, H, W, L))
		return 0;
	if (Parts_->Editor == H && IsApplicationReady())
	{
		LRESULT Handled{};
		if (NativeEditorMessage(H, M, W, L, Handled))
			return Handled;
	}
	const auto Result = DefSubclassProc(H, M, W, L);
	Input.After();
	return Result;
}

void TSearchBox::RefreshParts()
{
	// The search button occupies part of the edit frame, even when only its width changed.
	Detail::TEditAccess::Layout(*this, SWP_FRAMECHANGED);
}

bool TSearchBox::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	const auto Editor = Detail::TEditAccess::Parts(*this).Editor;
	if (Editor && reinterpret_cast<HWND>(L) == Editor)
	{
		if ((M == WM_CTLCOLOREDIT || M == WM_CTLCOLORSTATIC) && Detail::TEditAccess::SearchColors(*this, reinterpret_cast<HDC>(W), Result))
			return true;
		if (M == WM_COMMAND && HIWORD(W) == EN_CHANGE)
			Detail::TEditAccess::UpdateSearchButton(*this);
	}
	return TCustomEditBox::NativeMessage(M, W, L, Result);
}

LRESULT TSearchBox::EditPartProcedure(HWND H, UINT M, WPARAM W, LPARAM L)
{
	if (const auto Painted = Detail::TEditAccess::SearchPaint(*this, H, M, W, L))
		return *Painted;
	if (IsApplicationReady())
	{
		if (const auto Handled = Detail::TEditAccess::SearchInput(*this, H, M, W, L))
			return *Handled;
	}
	const auto Result = TCustomEditBox::EditPartProcedure(H, M, W, L);
	if ((M == WM_SETFOCUS || M == WM_KILLFOCUS) && IsWindow(H))
		Detail::TEditAccess::RedrawSearch(H);
	return Result;
}

bool TSearchBox::NativeEditorMessage(HWND H, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (GetSearchIndicator() == TSearchBoxIndicator::Text)
	{
		if (M == WM_GETDLGCODE && L && reinterpret_cast<const MSG*>(L)->wParam == VK_RETURN)
		{
			Result = DefSubclassProc(H, M, W, L) | DLGC_WANTMESSAGE;
			return true;
		}
		if (M == WM_CHAR && W == VK_RETURN)
		{
			InvokeSearch();
			Result = 0;
			return true;
		}
	}
	return TCustomEditBox::NativeEditorMessage(H, M, W, L, Result);
}

bool THotKey::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (ReadOnly_ && (Message == WM_GETDLGCODE || (Message >= WM_KEYFIRST && Message <= WM_KEYLAST)))
	{
		Result = DefWindowProcW(GetHandle(), Message, WParam, LParam);
		return true;
	}
	if (ReadOnly_ && (Message == WM_PAINT || Message == WM_PRINTCLIENT || Message == WM_ERASEBKGND))
		return Detail::PaintReadOnlyShortcut(GetHandle(), GetHotKeyText(), Message, WParam, LParam, Result);
	if (Message == WM_ERASEBKGND && Detail::DarkModeEnabled())
	{
		RECT Bounds{};
		GetClientRect(GetHandle(), &Bounds);
		FillRect(reinterpret_cast<HDC>(WParam), &Bounds, SystemColorBrush(!IsWindowEnabled(GetHandle()) ? COLOR_BTNFACE : COLOR_WINDOW));
		Result = TRUE;
		return true;
	}
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool THotKey::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && HIWORD(WParam) == EN_CHANGE)
	{
		Detail::TEditAccess::HotKeyChanged(*this);
		Result = 0;
		return true;
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

bool TCustomEditBox::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Detail::TEditAccess::Message(*this, Message, WParam, LParam, Result))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

void TCustomEditBox::CreateEditParts()
{
}

void TLabeledEdit::CreateEditParts()
{
	Detail::TEditAccess::Parts(*this).Label = Detail::TEditAccess::Child(*this, L"STATIC", SS_CENTERIMAGE | SS_NOPREFIX, 0, 2);
}

void TButtonedEdit::CreateEditParts()
{
	Detail::TEditAccess::CreateButtons(*this);
}

void TNumberBox::CreateEditParts()
{
	Detail::TEditAccess::CreateButtons(*this);
	const auto& P = Detail::TEditAccess::Parts(*this);
	SetWindowTextW(P.Left, L"−");
	SetWindowTextW(P.Right, L"+");
	Detail::TEditAccess::CreateSpin(*this);
}

void TNumericUpDown::CreateEditParts()
{
	Detail::TEditAccess::CreateSpin(*this);
}

void TDomainUpDown::CreateEditParts()
{
	Detail::TEditAccess::CreateSpin(*this);
}

void TCustomEditBox::ArrangeEditParts(RECT& Bounds, UINT Dpi)
{
	if (Parts_->Spin)
	{
		const int Width = std::min<int>(Bounds.right - Bounds.left, GetSystemMetricsForDpi(SM_CXVSCROLL, Dpi));
		Bounds.right -= Width;
		Detail::PlaceEditPart(Parts_->Spin, Bounds.right, Bounds.top, Width, Bounds.bottom - Bounds.top);
	}
}

void TLabeledEdit::ArrangeEditParts(RECT& Bounds, UINT Dpi)
{
	const auto& P = Detail::TEditAccess::Parts(*this);
	int X = Bounds.left, Y = Bounds.top, W = Bounds.right - X, H = Bounds.bottom - Y;
	SetWindowTextW(P.Label, LabelCaption_.c_str());
	const auto DC = GetDC(P.Label);
	const auto F = SendMessageW(P.Label, WM_GETFONT, 0, 0);
	const auto Old = F ? SelectObject(DC, reinterpret_cast<HGDIOBJ>(F)) : nullptr;
	RECT Extent{};
	DrawTextW(DC, LabelCaption_.c_str(), -1, &Extent, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
	if (Old)
		SelectObject(DC, Old);
	ReleaseDC(P.Label, DC);
	const int Gap = MulDiv(Spacing_, Dpi, 96);
	if (Position_ == TLabelPosition::Above || Position_ == TLabelPosition::Below)
	{
		const int LabelH = (std::min)(H, static_cast<int>(Extent.bottom));
		const bool Above = Position_ == TLabelPosition::Above;
		Detail::PlaceEditPart(P.Label, 0, Above ? 0 : H - LabelH, W, LabelH);
		H = (std::max)(0, H - LabelH - Gap);
		if (Above)
			Y = LabelH + Gap;
	}
	else
	{
		const int LabelW = (std::min)(W, static_cast<int>(Extent.right));
		const bool Left = Position_ == TLabelPosition::Left;
		Detail::PlaceEditPart(P.Label, Left ? 0 : W - LabelW, 0, LabelW, H);
		W = (std::max)(0, W - LabelW - Gap);
		if (Left)
			X = LabelW + Gap;
	}
	Bounds = { X, Y, X + W, Y + H };
}

void TButtonedEdit::ArrangeEditParts(RECT& Bounds, UINT Dpi)
{
	auto& P = Detail::TEditAccess::Parts(*this);
	EnableWindow(P.Left, LeftEnabled_);
	EnableWindow(P.Right, RightEnabled_);
	P.SetIcons(Images_.Get(), LeftImageIndex_, RightImageIndex_, TDpi(Dpi));
	int X = Bounds.left, Y = Bounds.top, W = Bounds.right - X, H = Bounds.bottom - Y;
	const int N = LeftVisible_ + RightVisible_;
	const int Width = N ? (std::min)(W / N, MulDiv(24, Dpi, 96)) : 0;
	SetWindowTextW(P.Left, LeftCaption_.c_str());
	SetWindowTextW(P.Right, RightCaption_.c_str());
	ShowWindow(P.Left, LeftVisible_ ? SW_SHOWNA : SW_HIDE);
	ShowWindow(P.Right, RightVisible_ ? SW_SHOWNA : SW_HIDE);
	if (LeftVisible_)
	{
		Detail::PlaceEditPart(P.Left, X, Y, Width, H);
		X += Width;
		W -= Width;
	}
	if (RightVisible_)
	{
		W -= Width;
		Detail::PlaceEditPart(P.Right, X + W, Y, Width, H);
	}
	Bounds = { X, Y, X + W, Y + H };
}

void TNumberBox::ArrangeEditParts(RECT& Bounds, UINT Dpi)
{
	const auto& P = Detail::TEditAccess::Parts(*this);
	int X = Bounds.left, Y = Bounds.top, W = Bounds.right - X, H = Bounds.bottom - Y;
	const auto Placement = GetSpinButtonPlacement();
	const bool Inline = Placement == TNumberSpinPlacement::Inline;
	ShowWindow(P.Left, Inline ? SW_SHOWNA : SW_HIDE);
	ShowWindow(P.Right, Inline ? SW_SHOWNA : SW_HIDE);
	ShowWindow(P.Spin, Placement == TNumberSpinPlacement::Compact ? SW_SHOWNA : SW_HIDE);
	if (Inline)
	{
		const int Width = std::min(W / 2, MulDiv(24, Dpi, 96));
		Detail::PlaceEditPart(P.Left, X, Y, Width, H);
		Detail::PlaceEditPart(P.Right, X + W - Width, Y, Width, H);
		X += Width;
		W -= Width * 2;
	}
	Bounds = { X, Y, X + W, Y + H };
	if (Placement == TNumberSpinPlacement::Compact)
		TCustomEditBox::ArrangeEditParts(Bounds, Dpi);
}

bool TMaskEdit::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (Detail::TEditAccess::TextChanged(*this, M, W, L) && !Mask_->Pattern.Empty())
	{
		Result = 0;
		const auto Draft = GetEditText();
		if (!Mask_->Pattern.AcceptDisplay(Draft))
		{
			RefreshText();
			return true;
		}
		// Each keystroke publishes the masked value. Keep the original until the edit ends or a new value is assigned.
		if (!Mask_->BeforeEdit && SendMessageW(reinterpret_cast<HWND>(L), EM_GETMODIFY, 0, 0))
			Mask_->BeforeEdit.emplace(GetText());
		const TComponentRef<TMaskEdit> Self(*this);
		CommitText(Mask_->Pattern.Value(Draft));
		if (Self)
			Detail::TEditAccess::Change(*this);
		return true;
	}
	return TCustomEditBox::NativeMessage(M, W, L, Result);
}

void TButtonedEdit::PressButton(int Side)
{
	if (!GetEnabled() || !(Side < 0 ? LeftVisible_ && LeftEnabled_ : RightVisible_ && RightEnabled_))
		return;
	const auto Menu = Menus_[Side > 0];
	if (!Menu)
	{
		Detail::ApplicationCallback(
			[&]
			{
				(Side < 0 ? OnLeft_ : OnRight_).Invoke();
			});
		return;
	}
	auto* Form = Detail::TFormAccess::Physical(*this);
	if (!Form || !Detail::TFormAccess::Input(*this))
		return;
	const TComponentRef<TButtonedEdit> Self(*this);
	const auto Window = GetHandle();
	RECT Bounds{};
	GetWindowRect(Window, &Bounds);
	Menu.Get()->Track(*Form, *this, { Bounds.left, Bounds.bottom },
		[&]
		{
			return Self && GetHandle() == Window && GetEnabled() && Menus_[Side > 0].Get() == Menu.Get() &&
				Detail::TFormAccess::Physical(*this) == Form && (Side < 0 ? LeftVisible_ && LeftEnabled_ : RightVisible_ && RightEnabled_);
		});
}

LRESULT TButtonedEdit::EditPartProcedure(HWND H, UINT M, WPARAM W, LPARAM L)
{
	if (M == WM_LBUTTONDOWN && Detail::TEditAccess::Ready(*this))
	{
		const auto& Parts = Detail::TEditAccess::Parts(*this);
		const int Side = H == Parts.Left ? -1 : H == Parts.Right ? 1 : 0;
		if (Side && Menus_[Side > 0])
		{
			PressButton(Side);
			return 0;
		}
	}
	return TCustomEditBox::EditPartProcedure(H, M, W, L);
}

bool TButtonedEdit::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (const auto Side = Detail::TEditAccess::ButtonClick(*this, M, W, L))
	{
		PressButton(Side);
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeMessage(M, W, L, Result);
}

void Detail::TEditAccess::CommitSpin(TCustomEditBox& Edit)
{
	const TComponentRef<TCustomEditBox> Self(Edit);
	if (!Edit.CommitText(Edit.GetEditText()) && Self)
		Edit.RefreshText();
}

// A keyboard button command leaves focus in the editor. Finish the same draft
// that a mouse click would have committed when the editor lost focus.
void Detail::TButtonAccess::DialogClick(TButtonControl& Button)
{
	const auto Focus = GetFocus();
	if (auto* Edit = TComponentAccess::As<TCustomEditBox>(TFormAccess::InputControl(Focus)); Edit && TEditAccess::Parts(*Edit).Editor == Focus &&
		TEditAccess::Parts(*Edit).Spin && !TControlAccess::IsCellEditor(*Edit) && TFormAccess::Physical(*Edit) == TFormAccess::Physical(Button))
	{
		const TComponentRef<TButtonControl> Self(Button);
		const auto Window = Button.GetHandle();
		TEditAccess::CommitSpin(*Edit);
		if (!Self || Button.GetHandle() != Window || GetFocus() != Focus || !Button.GetVisible())
			return;
	}
	Click(Button);
}

bool TCustomEditBox::NativeEditorMessage(HWND H, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (!Parts_->Spin || Detail::TControlAccess::IsCellEditor(*this))
		return false;
	if (M == WM_GETDLGCODE && L && reinterpret_cast<const MSG*>(L)->wParam == VK_RETURN)
	{
		Result = DefSubclassProc(H, M, W, L) | DLGC_WANTMESSAGE;
		return true;
	}
	if (M == WM_KILLFOCUS || (M == WM_CHAR && W == VK_RETURN))
	{
		const TComponentRef<TCustomEditBox> Self(*this);
		Detail::TEditAccess::CommitSpin(*this);
		Result = 0;
		return !Self || !IsWindow(H) || M == WM_CHAR;
	}
	return false;
}

bool TMaskEdit::NativeEditorMessage(HWND H, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (Mask_->Pattern.Empty())
		return TCustomEditBox::NativeEditorMessage(H, M, W, L, Result);
	if (M == WM_KILLFOCUS || M == WM_SETTEXT || M == WM_SETFOCUS)
		Mask_->BeforeEdit.reset();
	if (GetReadOnly())
		return TCustomEditBox::NativeEditorMessage(H, M, W, L, Result);
	if (W == VK_ESCAPE && !Detail::TControlAccess::IsCellEditor(*this))
	{
		const bool Modified = Mask_->BeforeEdit && *Mask_->BeforeEdit != GetText();
		if (M == WM_GETDLGCODE)
		{
			const auto* Key = reinterpret_cast<const MSG*>(L);
			// A held Escape must not cancel the dialog after its first press restored the text.
			if (Modified || (Key && (Key->lParam & (static_cast<LPARAM>(1) << 30))))
			{
				Result = DefSubclassProc(H, M, W, L) | DLGC_WANTMESSAGE;
				return true;
			}
		}
		else if (M == WM_KEYDOWN || M == WM_CHAR)
		{
			Result = 0;
			if (M == WM_KEYDOWN && Modified && !(L & (static_cast<LPARAM>(1) << 30)))
				SetText(*Mask_->BeforeEdit);
			return true;
		}
	}
	if (Detail::ApplyMaskInput(Mask_->Pattern, H, M, W, L, GetCharCase()))
	{
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeEditorMessage(H, M, W, L, Result);
}

bool TNumberBox::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (const auto Delta = Detail::TEditAccess::SpinDelta(*this, M, L))
	{
		Step(*Delta);
		Result = 1;
		return true;
	}

	if (const auto Side = Detail::TEditAccess::ButtonClick(*this, M, W, L))
	{
		Step(Side);
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeMessage(M, W, L, Result);
}

bool TNumberBox::NativeEditorMessage(HWND H, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (M == WM_SETFOCUS && !Detail::TControlAccess::IsCellEditor(*this))
		Detail::TEditAccess::Project(*this, EditableText());
	if ((M == WM_KEYDOWN || M == WM_CHAR) && W == VK_ESCAPE)
	{
		RefreshText();
		Result = 0;
		return true;
	}
	if (M == WM_KEYDOWN && UseUpDownKeys_ && !GetReadOnly() && (W == VK_UP || W == VK_DOWN || W == VK_PRIOR || W == VK_NEXT))
	{
		Step(W == VK_UP || W == VK_PRIOR ? 1 : -1, W == VK_PRIOR || W == VK_NEXT);
		Result = 0;
		return true;
	}
	if (M == WM_MOUSEWHEEL && UseMouseWheel_ && !GetReadOnly())
	{
		const auto Wheel = Detail::AccumulateScrollWheel(GET_WHEEL_DELTA_WPARAM(W), WheelResidual_);
		WheelResidual_ = Wheel.Residual;
		if (Wheel.Notches)
			Step(Wheel.Notches);
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeEditorMessage(H, M, W, L, Result);
}

bool TNumericUpDown::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (const auto Delta = Detail::TEditAccess::SpinDelta(*this, M, L))
	{
		Step(*Delta);
		Result = 1;
		return true;
	}

	if (Detail::TEditAccess::TextChanged(*this, M, W, L))
	{
		Detail::TEditAccess::Change(*this);
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeMessage(M, W, L, Result);
}

bool TNumericUpDown::NativeEditorMessage(HWND H, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (M == WM_KEYDOWN && (W == VK_UP || W == VK_DOWN))
	{
		Step(W == VK_UP ? 1 : -1);
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeEditorMessage(H, M, W, L, Result);
}

bool TDomainUpDown::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (const auto Delta = Detail::TEditAccess::SpinDelta(*this, M, L))
	{
		Step(*Delta);
		Result = 1;
		return true;
	}
	return TCustomEditBox::NativeMessage(M, W, L, Result);
}

bool TDomainUpDown::NativeEditorMessage(HWND H, UINT M, WPARAM W, LPARAM L, LRESULT& Result)
{
	if (M == WM_CHAR && W >= 32 && GetReadOnly())
	{
		const wchar_t Letter = static_cast<wchar_t>(W);
		const auto Index = FindPrefix(std::wstring_view(&Letter, 1), Index_ + 1);
		if (Index >= 0)
			SetItemIndex(Index);
		Result = 0;
		return true;
	}
	if (M == WM_KEYDOWN && (W == VK_UP || W == VK_DOWN))
	{
		Step(W == VK_UP ? 1 : -1);
		Result = 0;
		return true;
	}
	return TCustomEditBox::NativeEditorMessage(H, M, W, L, Result);
}
