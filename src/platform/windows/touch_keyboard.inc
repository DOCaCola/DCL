namespace
{
	struct TDrawnKey
	{
		UINT Code;
		const wchar_t* Caption;
		int Width = 4;
	};

	using TKeyRow = std::vector<TDrawnKey>;

	const std::vector<TKeyRow>& KeyboardRows(TTouchKeyboardLayout Layout)
	{
		static const std::vector<TKeyRow> Standard{ { { VK_ESCAPE, L"Esc" }, { '1', L"1" }, { '2', L"2" }, { '3', L"3" }, { '4', L"4" },
														{ '5', L"5" }, { '6', L"6" }, { '7', L"7" }, { '8', L"8" }, { '9', L"9" }, { '0', L"0" },
														{ VK_OEM_MINUS, L"-" }, { VK_OEM_PLUS, L"=" }, { VK_BACK, L"Backspace", 8 } },
			{ { VK_TAB, L"Tab", 6 }, { 'Q', L"Q" }, { 'W', L"W" }, { 'E', L"E" }, { 'R', L"R" }, { 'T', L"T" }, { 'Y', L"Y" }, { 'U', L"U" },
				{ 'I', L"I" }, { 'O', L"O" }, { 'P', L"P" }, { VK_OEM_4, L"[" }, { VK_OEM_6, L"]" }, { VK_OEM_5, L"\\", 6 } },
			{ { VK_CAPITAL, L"Caps", 7 }, { 'A', L"A" }, { 'S', L"S" }, { 'D', L"D" }, { 'F', L"F" }, { 'G', L"G" }, { 'H', L"H" }, { 'J', L"J" },
				{ 'K', L"K" }, { 'L', L"L" }, { VK_OEM_1, L";" }, { VK_OEM_7, L"'" }, { VK_RETURN, L"Enter", 9 } },
			{ { VK_SHIFT, L"Shift", 8 }, { 'Z', L"Z" }, { 'X', L"X" }, { 'C', L"C" }, { 'V', L"V" }, { 'B', L"B" }, { 'N', L"N" }, { 'M', L"M" },
				{ VK_OEM_COMMA, L"," }, { VK_OEM_PERIOD, L"." }, { VK_OEM_2, L"/" }, { VK_UP, L"↑" }, { VK_DELETE, L"Del" } },
			{ { VK_CONTROL, L"Ctrl", 6 }, { VK_MENU, L"Alt", 6 }, { VK_OEM_3, L"`" }, { VK_SPACE, L"Space", 30 }, { VK_LEFT, L"←" },
				{ VK_DOWN, L"↓" }, { VK_RIGHT, L"→" } } };
		static const std::vector<TKeyRow> NumPad{ { { VK_NUMLOCK, L"Num" }, { VK_DIVIDE, L"/" }, { VK_MULTIPLY, L"*" }, { VK_SUBTRACT, L"-" } },
			{ { VK_NUMPAD7, L"7" }, { VK_NUMPAD8, L"8" }, { VK_NUMPAD9, L"9" }, { VK_ADD, L"+" } },
			{ { VK_NUMPAD4, L"4" }, { VK_NUMPAD5, L"5" }, { VK_NUMPAD6, L"6" }, { VK_BACK, L"Back" } },
			{ { VK_NUMPAD1, L"1" }, { VK_NUMPAD2, L"2" }, { VK_NUMPAD3, L"3" }, { VK_RETURN, L"Enter" } },
			{ { VK_NUMPAD0, L"0", 12 }, { VK_DECIMAL, L"." } } };
		return Layout == TTouchKeyboardLayout::Standard ? Standard : NumPad;
	}

	template<class Visit>
	void VisitKeys(const TTouchKeyboard& K, Visit F)
	{
		RECT Client = ModernBounds(K);
		const auto& Rows = KeyboardRows(K.GetLayout());
		const int Count = static_cast<int>(Rows.size());
		for (int I = 0; I < Count; ++I)
		{
			int Width = 0;
			for (auto Key : Rows[I])
				Width += Key.Width;
			int X = 0;
			for (auto Key : Rows[I])
			{
				RECT Box{ MulDiv(X, Client.right, Width), MulDiv(I, Client.bottom, Count), MulDiv(X + Key.Width, Client.right, Width),
					MulDiv(I + 1, Client.bottom, Count) };
				F(Key, Box);
				X += Key.Width;
			}
		}
	}

	UINT KeyboardHit(const TTouchKeyboard& K, TPixelPoint P)
	{
		UINT Code = 0;
		VisitKeys(K,
			[&](auto Key, RECT R)
			{
				if (PtInRect(&R, { P.X, P.Y }))
					Code = Key.Code;
			});
		return Code;
	}

	bool ExtendedKey(UINT K)
	{
		return K == VK_LEFT || K == VK_RIGHT || K == VK_UP || K == VK_DOWN || K == VK_DELETE || K == VK_DIVIDE || K == VK_NUMLOCK;
	}
} // namespace

TTouchKeyboard::TTouchKeyboard(TConstructionKey Key)
	: TCustomControl(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 660, 210 });
}

void TTouchKeyboard::Refresh()
{
	if (HandleAllocated())
		Invalidate();
}

bool TTouchKeyboard::GetCapsLock() const
{
	return Sink_ ? Caps_ : (GetKeyState(VK_CAPITAL) & 1) != 0;
}

bool TTouchKeyboard::GetShift() const
{
	return Shift_;
}

void TTouchKeyboard::SendKey(unsigned Key)
{
	if (!Sink_)
	{
		GUITHREADINFO Foreground{ sizeof(Foreground) };
		const auto Focus = ::GetFocus();
		if (!Focus || !GetGUIThreadInfo(0, &Foreground) || Focus != Foreground.hwndFocus)
			return;
	}
	std::vector<INPUT> Inputs;
	auto Add = [&](unsigned Code, bool Up)
	{
		INPUT I{};
		I.type = INPUT_KEYBOARD;
		I.ki.wVk = static_cast<WORD>(Code);
		I.ki.wScan = static_cast<WORD>(MapVirtualKeyW(Code, MAPVK_VK_TO_VSC));
		I.ki.dwFlags = (Up ? KEYEVENTF_KEYUP : 0) | (ExtendedKey(Code) ? KEYEVENTF_EXTENDEDKEY : 0);
		Inputs.push_back(I);
	};
	std::vector<unsigned> Modifiers;
	for (const auto& [Flag, Code] :
		std::array{ std::pair{ Control_, UINT(VK_CONTROL) }, std::pair{ Alt_, UINT(VK_MENU) }, std::pair{ Shift_, UINT(VK_SHIFT) } })
		if (Flag && (Sink_ || !(GetKeyState(Code) & 0x8000)))
			Modifiers.push_back(Code);
	for (auto M : Modifiers)
		Add(M, false);
	Add(Key, false);
	Add(Key, true);
	for (auto It = Modifiers.rbegin(); It != Modifiers.rend(); ++It)
		Add(*It, true);
	if (Sink_)
		Sink_(Inputs, SinkData_);
	else if (SendInput(static_cast<UINT>(Inputs.size()), Inputs.data(), sizeof(INPUT)) != Inputs.size())
		NativeError("Send touch keyboard input");
}

void TTouchKeyboard::Press(unsigned Key)
{
	if (Key == VK_SHIFT)
		Shift_ = !Shift_;
	else if (Key == VK_MENU)
		Alt_ = !Alt_;
	else if (Key == VK_CONTROL)
		Control_ = !Control_;
	else
	{
		SendKey(Key);
		if (Key == VK_CAPITAL)
			Caps_ = !Caps_;
		if (!Repeated_)
			Shift_ = Control_ = Alt_ = false;
	}
	Refresh();
}

void TTouchKeyboard::Repeat()
{
	if (!Pressed_)
		return;
	if (!Repeated_)
	{
		Repeated_ = true;
		StopModernTimer(*this, Timer_);
		Timer_ = AnimationTimers(*this).Start({ TComponentRef<TComponent>(*this),
												  [](TComponent& C, Detail::TNativeSession&)
												  {
													  static_cast<TTouchKeyboard&>(C).Repeat();
												  } },
			Rate_);
	}
	if (Armed_)
		SendKey(Pressed_);
}

void TTouchKeyboard::ReleaseInteraction()
{
	StopModernTimer(*this, Timer_);
	Pressed_ = 0;
	Armed_ = Repeated_ = false;
}

void TTouchKeyboard::CancelInteraction()
{
	ReleaseInteraction();
	if (HandleAllocated() && GetCapture() == GetHandle())
		ReleaseCapture();
	Refresh();
}

bool TTouchKeyboard::NativeMessage(UINT Msg, WPARAM, LPARAM, LRESULT& Result)
{
	switch (Msg)
	{
		case WM_MOUSEACTIVATE:
			Result = MA_NOACTIVATE;
			return true;
		case WM_POINTERACTIVATE:
			Result = PA_NOACTIVATE;
			return true;
		default:
			return false;
	}
}

bool TTouchKeyboard::Input(const TCustomInput& V)
{
	if (!IsApplicationReady())
		return false;
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		CancelInteraction();
		Pressed_ = KeyboardHit(*this, V.ClientPosition);
		if (!Pressed_)
			return false;
		Armed_ = true;
		Detail::CaptureGesture(GetHandle());
		if (Rate_ && Delay_ && Pressed_ != VK_SHIFT && Pressed_ != VK_CONTROL && Pressed_ != VK_MENU && Pressed_ != VK_CAPITAL &&
			Pressed_ != VK_NUMLOCK)
			Timer_ = AnimationTimers(*this).Start({ TComponentRef<TComponent>(*this),
													  [](TComponent& C, Detail::TNativeSession&)
													  {
														  static_cast<TTouchKeyboard&>(C).Repeat();
													  } },
				Delay_);
		Refresh();
		return true;
	}
	if (Pressed_ && V.Kind == TCustomInputKind::PointerMove)
	{
		Armed_ = KeyboardHit(*this, V.ClientPosition) == Pressed_;
		Refresh();
		return true;
	}
	if (Pressed_ && V.Kind == TCustomInputKind::PointerUp && V.Button == TPointerButton::Left)
	{
		const auto Key = Pressed_;
		const bool Click = !Repeated_ && KeyboardHit(*this, V.ClientPosition) == Key;
		if (Repeated_)
			Shift_ = Control_ = Alt_ = false;
		CancelInteraction();
		if (Click)
			Press(Key);
		return true;
	}
	return false;
}

void TTouchKeyboard::Paint(HDC Dc, const RECT&)
{
	const auto Bounds = ModernBounds(*this);
	FillRect(Dc, &Bounds, ::Dcl::SystemColorBrush(COLOR_BTNFACE));
	const std::unique_ptr<std::remove_pointer_t<HTHEME>, decltype(&CloseThemeData)> Theme(
		::Dcl::Detail::OpenColorTheme(GetHandle(), L"BUTTON"), CloseThemeData);
	SetBkMode(Dc, TRANSPARENT);
	::SetTextColor(Dc, ::Dcl::SystemColor(GetEnabled() ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
	VisitKeys(*this,
		[&](TDrawnKey K, RECT Box)
		{
			bool Down = K.Code == Pressed_ && Armed_;
			Down |= (K.Code == VK_SHIFT && Shift_) || (K.Code == VK_CONTROL && Control_) || (K.Code == VK_MENU && Alt_) ||
				(K.Code == VK_CAPITAL && GetCapsLock());
			InflateRect(&Box, -1, -1);
			if (Theme)
				DrawThemeBackground(Theme.get(), Dc, BP_PUSHBUTTON, !GetEnabled() ? PBS_DISABLED : Down ? PBS_PRESSED : PBS_NORMAL, &Box, nullptr);
			else
				DrawFrameControl(Dc, &Box, DFC_BUTTON, DFCS_BUTTONPUSH | (Down ? DFCS_PUSHED : 0));
			std::wstring Label(K.Caption);
			if (Layout_ == TTouchKeyboardLayout::Standard && ((K.Code >= '0' && K.Code <= 'Z') || (K.Code >= VK_OEM_1 && K.Code <= VK_OEM_8)))
			{
				BYTE State[256]{};
				State[VK_SHIFT] = Shift_ ? 0x80 : 0;
				State[VK_CAPITAL] = GetCapsLock() ? 1 : 0;
				wchar_t Text[8]{};
				const auto Layout = GetKeyboardLayout(0);
				const int Count =
					ToUnicodeEx(K.Code, MapVirtualKeyExW(K.Code, MAPVK_VK_TO_VSC, Layout), State, Text, static_cast<int>(std::size(Text)), 4, Layout);
				if (Count)
					Label.assign(Text, std::abs(Count));
			}
			DrawTextW(
				Dc, Label.c_str(), static_cast<int>(Label.size()), &Box, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
		});
}
