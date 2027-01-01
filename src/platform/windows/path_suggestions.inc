struct TPathEdit::TCompletion
{
	Microsoft::WRL::ComPtr<IACList2> Source;
	Microsoft::WRL::ComPtr<IAutoComplete2> Edit;
	HWND Popup = nullptr;

	// The shell creates an unowned popup when enabling suggestions or setting the editor font.
	// Observe just that call so another edit's dropdown on this thread is never themed.
	struct TPopupCreation
	{
		inline static thread_local TPopupCreation* Current = nullptr;
		TPopupCreation* Previous = Current;
		HHOOK Hook = SetWindowsHookExW(WH_CBT, Observe, nullptr, GetCurrentThreadId());
		HWND Window = nullptr;

		TPopupCreation()
		{
			if (!Hook)
				NativeError("SetWindowsHookExW path suggestions");
			Current = this;
		}

		~TPopupCreation()
		{
			Current = Previous;
			if (!UnhookWindowsHookEx(Hook))
				FatalNativeCleanup();
		}

		static LRESULT CALLBACK Observe(int Code, WPARAM W, LPARAM L) noexcept
		{
			if (Current && Code == HCBT_CREATEWND)
			{
				wchar_t Class[64]{};
				const auto Window = reinterpret_cast<HWND>(W);
				if (GetClassNameW(Window, Class, 64) && !wcscmp(Class, L"Auto-Suggest Dropdown"))
					Current->Window = Window;
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}
	};

	Detail::TNativeSession& Session;

	// The shell owns the list and supplies its text on demand. Its own renderer
	// uses system window colors even when the list view has a dark theme.
	static void DrawRow(const DRAWITEMSTRUCT& Row)
	{
		std::wstring Label(128, L'\0');
		LVITEMW Item{};
		for (;;)
		{
			Item.pszText = Label.data();
			Item.cchTextMax = static_cast<int>(Label.size());
			const auto Count = SendMessageW(Row.hwndItem, LVM_GETITEMTEXTW, Row.itemID, reinterpret_cast<LPARAM>(&Item));
			if (Count < Item.cchTextMax - 1)
			{
				Label.resize(Count);
				break;
			}
			Label.resize(Label.size() * 2);
		}

		const bool Highlight = (Row.itemState & (ODS_SELECTED | ODS_HOTLIGHT)) != 0;
		const auto Dc = Row.hDC;
		const auto Paper = SetBkColor(Dc, Highlight ? GetSysColor(COLOR_HIGHLIGHT) : Detail::DarkViewBackground);
		const auto Ink = ::SetTextColor(Dc, Highlight ? GetSysColor(COLOR_HIGHLIGHTTEXT) : Detail::DarkViewText);
		ExtTextOutW(Dc, 0, 0, ETO_OPAQUE, &Row.rcItem, nullptr, 0, nullptr);
		auto Bounds = Row.rcItem;
		Bounds.left += MulDiv(5, GetDpiForWindow(Row.hwndItem), 96);
		OffsetRect(&Bounds, 0, 1);
		DrawTextW(Dc, Label.c_str(), static_cast<int>(Label.size()), &Bounds, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		::SetTextColor(Dc, Ink);
		SetBkColor(Dc, Paper);
	}

	static LRESULT CALLBACK Paint(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data) noexcept
	{
		auto& Completion = *reinterpret_cast<TCompletion*>(Data);
		if (Message == WM_NCDESTROY)
		{
			if (Window == Completion.Popup)
				Completion.Popup = nullptr;
			RemoveWindowSubclass(Window, Paint, Id);
		}
		else if (Detail::DarkModeEnabled())
		{
			try
			{
				if (Window == Completion.Popup)
				{
					if (Message == WM_DRAWITEM)
					{
						const auto& Row = *reinterpret_cast<const DRAWITEMSTRUCT*>(L);
						if (Row.CtlType == ODT_LISTVIEW && Row.itemID != UINT_MAX)
						{
							DrawRow(Row);
							return TRUE;
						}
					}
				}
				else if (Message == WM_PAINT || Message == WM_PRINTCLIENT)
				{
					std::optional<Detail::TNativePaintScope> Scope;
					const auto Dc = Message == WM_PAINT ? Scope.emplace(Window).GetDc() : reinterpret_cast<HDC>(W);
					RECT Bounds{};
					GetClientRect(Window, &Bounds);
					const auto Theme = Completion.Session.DarkScrollBars.Prepare(GetDpiForWindow(Window));
					if (Theme)
					{
						const auto Side = GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_LAYOUTRTL ? SZB_LEFTALIGN : SZB_RIGHTALIGN;
						DrawThemeBackground(Theme->GetHandle(), Dc, SBP_LOWERTRACKVERT, SCRBS_NORMAL, &Bounds, nullptr);
						DrawThemeBackground(Theme->GetHandle(), Dc, SBP_SIZEBOX, Side, &Bounds, nullptr);
					}
					return 0;
				}
			}
			catch (...)
			{
				Completion.Session.Report(std::current_exception());
				return 0;
			}
		}
		return DefSubclassProc(Window, Message, W, L);
	}

	HWND Grip() const
	{
		HWND Child = nullptr;
		while ((Child = FindWindowExW(Popup, Child, WC_SCROLLBARW, nullptr)) != nullptr)
			if (GetWindowLongPtrW(Child, GWL_STYLE) & (SBS_SIZEBOX | SBS_SIZEGRIP))
				return Child;
		return nullptr;
	}

	void Detach() noexcept
	{
		if (Popup)
		{
			if (auto Corner = Grip())
				RemoveWindowSubclass(Corner, Paint, 1);
			RemoveWindowSubclass(Popup, Paint, 1);
			Popup = nullptr;
		}
	}

	~TCompletion()
	{
		Detach();
	}

	void UpdateColors()
	{
		if (!Popup)
			return;
		Detail::ApplyWindowTreeColorMode(Popup, true);
		if (const auto List = FindWindowExW(Popup, nullptr, WC_LISTVIEWW, nullptr))
			ListView_SetBkColor(List, Detail::DarkModeEnabled() ? Detail::DarkViewBackground : GetSysColor(COLOR_WINDOW));
		RedrawWindow(Popup, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ERASE | RDW_ALLCHILDREN);
	}

	template<class F>
	void TrackPopup(F&& Apply)
	{
		HWND Created{};
		{
			TPopupCreation Creation;
			Apply();
			Created = Creation.Window;
		}
		if (!Created)
			return;
		Detach();
		Popup = Created;
		const auto Data = reinterpret_cast<DWORD_PTR>(this);
		if (!SetWindowSubclass(Popup, Paint, 1, Data))
			NativeError("Subclass path suggestions");
		if (auto Corner = Grip(); Corner && !SetWindowSubclass(Corner, Paint, 1, Data))
			NativeError("Subclass path suggestion grip");
		if (Detail::DarkModeEnabled())
			UpdateColors();
	}

	static void Check(HRESULT Result)
	{
		if (FAILED(Result))
			throw std::system_error(Result, std::system_category(), "Configure path completion");
	}

	TCompletion(HWND Editor, Detail::TNativeSession& Native)
		: Session(Native)
	{
		Check(CoCreateInstance(CLSID_ACListISF, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Source)));
		Check(CoCreateInstance(CLSID_AutoComplete, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Edit)));
		Check(Edit->Init(Editor, Source.Get(), nullptr, nullptr));
	}

	void Configure(TPathKind Kind, TAutoCompleteMode Mode)
	{
		DWORD Options = ACLO_CURRENTDIR | ACLO_MYCOMPUTER | (Kind == TPathKind::Folder ? ACLO_FILESYSDIRS : ACLO_FILESYSONLY);
		DWORD Previous{};
		Check(Source->GetOptions(&Previous));
		if (Options != Previous)
		{
			Check(Source->SetOptions(Options));
			Microsoft::WRL::ComPtr<IAutoCompleteDropDown> DropDown;
			Check(Edit.As(&DropDown));
			Check(DropDown->ResetEnumerator());
		}
		DWORD Flags = 0;
		if (Mode == TAutoCompleteMode::Suggest || Mode == TAutoCompleteMode::SuggestAppend)
			Flags |= ACO_AUTOSUGGEST;
		if (Mode == TAutoCompleteMode::Append || Mode == TAutoCompleteMode::SuggestAppend)
			Flags |= ACO_AUTOAPPEND;
		TrackPopup(
			[&]
			{
				Check(Edit->SetOptions(Flags));
				Check(Edit->Enable(TRUE));
			});
	}
};
