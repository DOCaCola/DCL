class TDataModulesPageCheck final : public TDataModulesPage
{
public:
	using TDataModulesPage::TDataModulesPage;

protected:
	bool OptionApplied() override
	{
		return FlagWidth(TreeFlags()) == Pixels(24) && FlagWidth(ListFlags(Demo<TListView>("ByArrival"))) == Pixels(24);
	}

	// The color dialog is not opened. The check gives the module a color, as the dialog does after OK.
	void VerifyExample() override
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		const auto openGuide = [this]
		{
			SendMessageW(Demo<TButton>("OpenGuide").GetHandle(), BM_CLICK, 0, 0);
		};
		openGuide();
		auto& guide = Guide.GetRoot();
		const auto window = guide.GetHandle();
		expect(IsWindowVisible(window) && GetWindow(window, GW_OWNER) == HostForm().GetHandle() && LoggedDetails == L"The priority guide is open",
			"The priority guide did not open");
		openGuide();
		expect(&Guide.GetRoot() == &guide && guide.GetHandle() == window, "A second click opened another priority guide");

		auto& arrivals = Demo<TListView>("ByArrival");
		auto& levels = *GetFormComponent<TListView>(guide, "Levels").Get();
		auto* flags = Demo<TTreeView>("ByPriority").GetImages().Get();
		expect(flags && arrivals.GetSmallImages().Get() == flags && levels.GetSmallImages().Get() == flags && SharedImages().Name == "SharedImages",
			"The page and the guide do not share one image list");

		// A new color for the urgent flag appears in the tree, the list and the other window. The first row of each is urgent.
		const auto painted = [&](COLORREF color)
		{
			return TreeFlagColor() == color && ListFlagColor(arrivals) == color && ListFlagColor(levels) == color;
		};
		expect(painted(RGB(0xE0, 0x3A, 0x3E)), "The stored urgent flag is not painted in both windows");
		SharedImages().PaintUrgent({ 0x7B, 0x3F, 0xC4 });
		expect(painted(RGB(0x7B, 0x3F, 0xC4)), "The new color did not reach every flag");

		// Both windows have a button for the action that restores the color. The new color enabled them, and using one disables both.
		const auto pageOriginal = Demo<TButton>("OriginalColor").GetHandle();
		const auto guideOriginal = GetFormComponent<TButton>(guide, "OriginalColor").Get()->GetHandle();
		expect(IsWindowEnabled(pageOriginal) && IsWindowEnabled(guideOriginal), "The new color did not enable Original color in both windows");
		SendMessageW(guideOriginal, BM_CLICK, 0, 0);
		expect(painted(RGB(0xE0, 0x3A, 0x3E)) && LoggedDetails == L"The urgent flag has its original color, chosen in Priority guide",
			"Original color in the guide did not return the first color to every flag");
		expect(!IsWindowEnabled(pageOriginal) && !IsWindowEnabled(guideOriginal), "Original color is still enabled after it was used");

		// The check boxes of both windows and the item of the shared context menu are one action.
		const auto guideLarger = GetFormComponent<TCheckBox>(guide, "LargerFlags").Get()->GetHandle();
		const auto larger = [&](bool on)
		{
			return OptionChecked() == on && OptionApplied() == on && (SendMessageW(guideLarger, BM_GETCHECK, 0, 0) == BST_CHECKED) == on &&
				FlagWidth(ListFlags(levels)) == Pixels(on ? 24 : 16);
		};
		SendMessageW(guideLarger, BM_CLICK, 0, 0);
		expect(larger(true) && LoggedDetails == L"The flags are 24 pixels wide, chosen in Priority guide",
			"Larger flags in the guide did not reach the page");
		ToggleOption();
		expect(larger(false) && LoggedDetails == std::format(L"The flags are 16 pixels wide, chosen in {}", HostForm().Caption),
			"Larger flags on the page did not reach the guide");
		ChooseLastMenuItem(levels);
		expect(larger(true) && LoggedDetails == L"The flags are 24 pixels wide, chosen in Priority guide",
			"The context menu of the guide did not switch the flags");
		ChooseLastMenuItem(Demo<TTreeView>("ByPriority"));
		expect(larger(false) && LoggedDetails == std::format(L"The flags are 16 pixels wide, chosen in {}", HostForm().Caption),
			"The context menu of the page did not switch the flags");

		SendMessageW(GetFormComponent<TButton>(guide, "CloseGuide").Get()->GetHandle(), BM_CLICK, 0, 0);
		expect(!IsWindow(window), "Close did not close the priority guide");
		openGuide();
		SetPageActive(false);
		expect(!guide.HandleAllocated(), "Leaving the page did not close the priority guide");
		SetPageActive(true);
	}

private:
	inline static bool MenuWasOpened = false;

	// Runs inside the menu's own message loop. Up goes to the last item, and Enter chooses it.
	static void CALLBACK MenuOpened(HWINEVENTHOOK, DWORD, HWND menu, LONG, LONG, DWORD, DWORD)
	{
		MenuWasOpened = true;
		PostMessageW(menu, WM_KEYDOWN, VK_UP, 1);
		PostMessageW(menu, WM_KEYDOWN, VK_RETURN, 1);
	}

	// Opens the control's context menu with the keyboard request that Shift+F10 sends.
	static void ChooseLastMenuItem(TWinControl& control)
	{
		const auto window = control.GetHandle();
		SetFocus(window);
		MenuWasOpened = false;
		const auto hook = SetWinEventHook(EVENT_SYSTEM_MENUPOPUPSTART, EVENT_SYSTEM_MENUPOPUPSTART, nullptr, MenuOpened, GetCurrentProcessId(),
			GetCurrentThreadId(), WINEVENT_OUTOFCONTEXT);
		SendMessageW(window, WM_CONTEXTMENU, reinterpret_cast<WPARAM>(window), MAKELPARAM(-1, -1));
		UnhookWinEvent(hook);
		if (!MenuWasOpened)
			throw std::logic_error("The shared context menu did not open");
	}

	int Pixels(int logical)
	{
		return MulDiv(logical, static_cast<int>(GetDpiForWindow(GetHandle())), 96);
	}

	HIMAGELIST TreeFlags()
	{
		return TreeView_GetImageList(Demo<TTreeView>("ByPriority").GetHandle(), TVSIL_NORMAL);
	}

	static HIMAGELIST ListFlags(TListView& list)
	{
		return ListView_GetImageList(list.GetHandle(), LVSIL_SMALL);
	}

	static int FlagWidth(HIMAGELIST flags)
	{
		int width = 0, height = 0;
		ImageList_GetIconSize(flags, &width, &height);
		return width;
	}

	// The cloth of the urgent flag covers the middle of the picture at 9 by 6 of its 16 units.
	static POINT Cloth(int left, int top, int bottom, HIMAGELIST flags)
	{
		const int size = FlagWidth(flags);
		return { left + size * 9 / 16, (top + bottom - size) / 2 + size * 6 / 16 };
	}

	COLORREF TreeFlagColor()
	{
		const auto tree = Demo<TTreeView>("ByPriority").GetHandle();
		RECT text{};
		TreeView_GetItemRect(tree, TreeView_GetRoot(tree), &text, TRUE);
		// The picture ends a few pixels before the text.
		const int size = FlagWidth(TreeFlags());
		return PaintedColor(tree, Cloth(text.left - size - Pixels(3), text.top, text.bottom, TreeFlags()));
	}

	static COLORREF ListFlagColor(TListView& list)
	{
		RECT icon{};
		ListView_GetItemRect(list.GetHandle(), 0, &icon, LVIR_ICON);
		return PaintedColor(list.GetHandle(), Cloth(icon.left, icon.top, icon.bottom, ListFlags(list)));
	}
};
