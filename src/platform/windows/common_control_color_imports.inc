// Restore borrowed color entries before this runtime unloads or returns to the light theme.
HTHEME WINAPI OpenCommonControlNonclient(HWND Window, LPCWSTR Class)
{
	if (Dark.load() && Class && !_wcsicmp(Class, L"ScrollBar"))
		return ThemeApi().OpenNonclient(nullptr, L"Explorer::ScrollBar");
	return ThemeApi().OpenNonclient(Window, Class);
}

DWORD WINAPI CommonControlSystemColor(int Index)
{
	if (Dark.load())
	{
		if (Index == COLOR_3DFACE)
			return SystemColor(COLOR_3DSHADOW); // list grid lines
		if (Index == COLOR_WINDOW || Index == COLOR_WINDOWTEXT || Index == COLOR_GRAYTEXT || Index == COLOR_HOTLIGHT)
			return SystemColor(Index);
	}
	return GetSysColor(Index);
}
// A task dialog uses both implicit-DPI and monitor-DPI theme handles. Compare
// their identities because theme part numbers also occur in unrelated controls.
struct TTaskDialogColors;
thread_local TTaskDialogColors* TaskDialogColors = nullptr;

struct TTaskDialogColors
{
	TTaskDialogColors* Previous = TaskDialogColors;

	struct TThemes
	{
		HTHEME Panel{}, Text{}, DarkTheme{};

		void Open(UINT Dpi)
		{
			const auto Class = [Dpi](const wchar_t* Name)
			{
				return Dpi ? OpenThemeDataForDpi(nullptr, Name, Dpi) : OpenThemeData(nullptr, Name);
			};
			Panel = Class(L"TaskDialog");
			Text = Class(L"TaskDialogStyle");
			DarkTheme = Class(L"DarkMode_Explorer::TaskDialog");
		}

		void Close()
		{
			if (DarkTheme)
				CloseThemeData(DarkTheme);
			if (Text)
				CloseThemeData(Text);
			if (Panel)
				CloseThemeData(Panel);
		}

		bool Matches(HTHEME Handle) const
		{
			return Handle && (Handle == Panel || Handle == Text || Handle == DarkTheme);
		}
	} Default, Monitor;

	UINT Dpi{};
	HWND Window{};

	explicit TTaskDialogColors(HWND Owner)
	{
		PrepareThemes(Owner);
		TaskDialogColors = this;
	}

	~TTaskDialogColors()
	{
		TaskDialogColors = Previous;
		Monitor.Close();
		Default.Close();
	}

	void PrepareThemes(HWND W)
	{
		if (!Dark.load())
			return;
		if (!Default.Panel)
			Default.Open(0);
		const UINT Current = GetDpiForWindow(W);
		if (Dpi == Current)
			return;
		Monitor.Close();
		Dpi = Current;
		Monitor.Open(Dpi);
	}

	HTHEME For(HTHEME Handle)
	{
		if (!Default.Panel)
			PrepareThemes(Window);
		if (Default.Matches(Handle))
			return Default.DarkTheme;
		if (Window && !Monitor.Matches(Handle))
			PrepareThemes(Window);
		return Monitor.Matches(Handle) ? Monitor.DarkTheme : nullptr;
	}
};

HRESULT WINAPI TaskDialogTextColor(HTHEME Theme, int Part, int State, int Property, COLORREF* Color)
{
	if (Dark.load() && TaskDialogColors && Property == TMT_TEXTCOLOR)
	{
		switch (Part)
		{
			case TDLG_MAININSTRUCTIONPANE:
			case TDLG_EXPANDEDCONTENT:
			case TDLG_CONTENTPANE:
			case TDLG_EXPANDOTEXT:
			case TDLG_VERIFICATIONTEXT:
			case TDLG_FOOTNOTEPANE:
			case TDLG_EXPANDEDFOOTERAREA:
				if (const auto Target = TaskDialogColors->For(Theme))
					return GetThemeColor(Target, Part, State, Property, Color);
		}
	}
	return GetThemeColor(Theme, Part, State, Property, Color);
}

HRESULT WINAPI TaskDialogPanelBackground(HTHEME Theme, HDC Dc, int Part, int State, const RECT* Bounds, const DTBGOPTS* Options)
{
	if (Dark.load() && TaskDialogColors && Bounds && (Part == TDLG_PRIMARYPANEL || Part == TDLG_SECONDARYPANEL || Part == TDLG_FOOTNOTEPANE))
	{
		if (const auto Target = TaskDialogColors->For(Theme))
		{
			COLORREF Color;
			if ((!Options || !(Options->dwFlags & ~DTBG_CLIPRECT)) &&
				SUCCEEDED(GetThemeColor(Target, Part == TDLG_PRIMARYPANEL ? Part : TDLG_FOOTNOTEPANE, State, TMT_FILLCOLOR, &Color)))
			{
				RECT Paint = *Bounds;
				if (Options && (Options->dwFlags & DTBG_CLIPRECT))
					IntersectRect(&Paint, Bounds, &Options->rcClip);
				const auto Old = SetDCBrushColor(Dc, Color);
				FillRect(Dc, &Paint, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
				SetDCBrushColor(Dc, Old);
				return S_OK;
			}
			Theme = Target;
		}
	}
	return DrawThemeBackgroundEx(Theme, Dc, Part, State, Bounds, Options);
}

struct TCommonControlColorImports
{
	struct TEntry
	{
		ULONG_PTR* Slot = nullptr;
		ULONG_PTR Previous = 0;
		ULONG_PTR Replacement = 0;

		void Exchange(ULONG_PTR From, ULONG_PTR To)
		{
			DWORD Protection;
			if (!VirtualProtect(Slot, sizeof(*Slot), PAGE_READWRITE, &Protection))
				throw std::system_error(GetLastError(), std::system_category(), "Open common-control color import");
			InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(Slot), reinterpret_cast<void*>(To), reinterpret_cast<void*>(From));
			DWORD Ignored;
			if (!VirtualProtect(Slot, sizeof(*Slot), Protection, &Ignored))
				std::terminate();
		}

		void Bind(IMAGE_THUNK_DATA& Import, ULONG_PTR Function)
		{
			Slot = &Import.u1.Function;
			Previous = *Slot;
			Replacement = Function;
			Exchange(Previous, Replacement);
		}

		void Restore()
		{
			if (Slot)
			{
				Exchange(Replacement, Previous);
				Slot = nullptr;
			}
		}
	} Color, Scroll, DialogText, DialogBackground, Link;

	HMODULE RichEdit{};

	void UseRichEdit(HWND Window)
	{
		if (RichEdit)
			return;
		const auto Address = reinterpret_cast<LPCWSTR>(GetClassLongPtrW(Window, GCLP_HMODULE));
		if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, Address, &RichEdit))
			throw std::system_error(GetLastError(), std::system_category(), "Locate Rich Edit");
		BindColors(RichEdit, Link, Detail::RichEditSystemColor);
	}

	void SetDark(bool Enabled)
	{
		if (!Enabled)
		{
			if (RichEdit)
			{
				Link.Restore();
				FreeLibrary(RichEdit);
				RichEdit = nullptr;
			}
			DialogBackground.Restore();
			DialogText.Restore();
			Color.Restore();
			Scroll.Restore();
			return;
		}
		HMODULE Module{};
		if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<LPCWSTR>(&ImageList_Create), &Module))
			throw std::system_error(GetLastError(), std::system_category(), "Locate common controls");
		BindColors(Module, Color, CommonControlSystemColor);
	}

	void BindColors(HMODULE Module, TEntry& Palette, decltype(&GetSysColor) Function)
	{
		const auto Base = reinterpret_cast<BYTE*>(Module);
		const auto Headers = reinterpret_cast<const IMAGE_NT_HEADERS*>(Base + reinterpret_cast<const IMAGE_DOS_HEADER*>(Base)->e_lfanew);
		const auto* Dir = Headers->OptionalHeader.DataDirectory;
		const auto Imports = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(Base + Dir[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
		for (auto D = Imports; D->Name && !Palette.Slot; ++D)
		{
			auto I = reinterpret_cast<IMAGE_THUNK_DATA*>(Base + D->FirstThunk);
			for (; I->u1.Function; ++I)
				if (I->u1.Function == reinterpret_cast<ULONG_PTR>(&GetSysColor))
				{
					Palette.Bind(*I, reinterpret_cast<ULONG_PTR>(Function));
					break;
				}
		}
		const auto Delayed = Dir[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress;
		if (!Delayed)
			return;
		for (auto D = reinterpret_cast<const IMAGE_DELAYLOAD_DESCRIPTOR*>(Base + Delayed); D->DllNameRVA; ++D)
		{
			const bool Themes = Module != RichEdit && !_stricmp(reinterpret_cast<const char*>(Base + D->DllNameRVA), "uxtheme.dll");
			if (!Themes && Palette.Slot)
				continue;
			auto Names = reinterpret_cast<const IMAGE_THUNK_DATA*>(Base + D->ImportNameTableRVA);
			auto Slots = reinterpret_cast<IMAGE_THUNK_DATA*>(Base + D->ImportAddressTableRVA);
			for (size_t I = 0; Names[I].u1.Ordinal; ++I)
			{
				const auto Name = Names[I].u1.Ordinal;
				if (Themes && Name == (IMAGE_ORDINAL_FLAG | 49) && ThemeApi().OpenNonclient)
					Scroll.Bind(Slots[I], reinterpret_cast<ULONG_PTR>(&OpenCommonControlNonclient));
				else if (Themes && Name == (IMAGE_ORDINAL_FLAG | 47))
					DialogBackground.Bind(Slots[I], reinterpret_cast<ULONG_PTR>(&TaskDialogPanelBackground));
				else if (!IMAGE_SNAP_BY_ORDINAL(Name))
				{
					const auto* Entry = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(Base + Name);
					if (!Palette.Slot && !strcmp(Entry->Name, "GetSysColor"))
						Palette.Bind(Slots[I], reinterpret_cast<ULONG_PTR>(Function));
					else if (Themes && !strcmp(Entry->Name, "GetThemeColor"))
						DialogText.Bind(Slots[I], reinterpret_cast<ULONG_PTR>(&TaskDialogTextColor));
				}
			}
		}
	}
};

TCommonControlColorImports& CommonControlColorImports()
{
	static TCommonControlColorImports Imports;
	return Imports;
}
