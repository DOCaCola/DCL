class TListViewsPageCheck final : public TListViewsPage
{
public:
	using TListViewsPage::TListViewsPage;

protected:
	bool OptionApplied() override
	{
		return !Demo<TListView>("VirtualReport").ReadOnly;
	}

	void VerifyExample() override
	{
		auto& list = Demo<TListView>("VirtualReport");
		if (!list.OwnerData || list.GetItemCount() != 100000)
			throw std::logic_error("Virtual report count differs");
		wchar_t text[64]{};
		NMLVDISPINFOW info{};
		info.hdr.hwndFrom = list.GetHandle();
		info.hdr.code = LVN_GETDISPINFOW;
		info.item.mask = LVIF_TEXT;
		info.item.iItem = 99999;
		info.item.pszText = text;
		info.item.cchTextMax = static_cast<int>(std::size(text));
		SendMessageW(::GetParent(list.GetHandle()), WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&info));
		if (std::wstring_view(text) != L"Document 100000")
			throw std::logic_error("Last virtual record has no text");
		const auto nativeGridLines = [&list]
		{
			return (ListView_GetExtendedListViewStyle(list.GetHandle()) & LVS_EX_GRIDLINES) != 0;
		};
		const auto gridLines = Control<TCheckBox>("Views.Example.Options.GridLines").GetHandle();
		if (!list.GridLines || !nativeGridLines())
			throw std::logic_error("Virtual report shows no grid lines");
		SendMessageW(gridLines, BM_CLICK, 0, 0);
		if (list.GridLines || nativeGridLines())
			throw std::logic_error("Grid lines option did not hide the report grid lines");
		SendMessageW(gridLines, BM_CLICK, 0, 0);
		if (!list.GridLines || !nativeGridLines())
			throw std::logic_error("Grid lines option did not restore the report grid lines");
		VerifyRename();
		VerifyViews();
		VerifyRecordRename();
		VerifyPacking();
	}

	// Clicks, arrow keys and drags as a user does. A drag starts natively: the list sees the button go down and the pointer
	// move past the drag threshold before the button comes up.
	void VerifyPacking()
	{
		const auto expect = [](bool ok, const char* failure)
		{
			if (!ok)
				throw std::logic_error(failure);
		};
		auto& available = Demo<TListView>("Available");
		auto& suitcase = Demo<TListView>("Suitcase");
		const auto storedAvailable = available.GetItems(), storedSuitcase = suitcase.GetItems();
		const auto keys = [](const TListView& list)
		{
			std::vector<std::string> result;
			for (const auto& item : list.GetItems().GetValues())
				result.push_back(item.Key);
			return result;
		};
		const auto row = [](const TListView& list, std::string_view key)
		{
			return *list.GetItemRect(key);
		};
		// The button-up is queued before the button-down, so the list's own drag check sees a plain click. A disabled row takes
		// the button-down without that check, so a button-up still queued afterwards is removed.
		const auto click = [&](TListView& list, std::string_view key)
		{
			const auto bounds = row(list, key);
			const auto point = MAKELPARAM(bounds.Left + 24, bounds.Top + bounds.Height / 2);
			PostMessageW(list.GetHandle(), WM_LBUTTONUP, 0, point);
			SendMessageW(list.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, point);
			MSG pending{};
			PeekMessageW(&pending, list.GetHandle(), WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE);
		};
		const auto beginDrag = [&](TListView& list, std::string_view key)
		{
			const auto bounds = row(list, key);
			const auto window = list.GetHandle();
			const int x = bounds.Left + 24, y = bounds.Top + bounds.Height / 2;
			const auto moved = MAKELPARAM(x + 4 * GetSystemMetrics(SM_CXDRAG), y);
			PostMessageW(window, WM_MOUSEMOVE, MK_LBUTTON, moved);
			PostMessageW(window, WM_LBUTTONUP, 0, moved);
			SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
			MSG pending{};
			PeekMessageW(&pending, window, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE);
			expect(GetCapture() == window, "Dragging a row did not start a drag");
			return window;
		};
		// The source list holds the pointer during a drag, so the pointer messages go to it in its own coordinates.
		const auto pointer = [](HWND source, UINT message, const TListView& target, int y)
		{
			POINT point{ 40, y };
			MapWindowPoints(target.GetHandle(), source, &point, 1);
			SendMessageW(source, message, message == WM_MOUSEMOVE ? MK_LBUTTON : 0, MAKELPARAM(point.x, point.y));
		};
		const auto lineAt = [](const TListView& list, int y)
		{
			RECT client{};
			GetClientRect(list.GetHandle(), &client);
			return PaintedColor(list.GetHandle(), { client.right / 2, y }) == SystemColor(COLOR_HIGHLIGHT);
		};
		const auto weight = [this]
		{
			return std::wstring(Demo<TLabel>("PackedWeight").Caption);
		};
		const std::vector<std::string> packed{ "papers.passport", "clothes.socks", "tech.charger" };
		expect(keys(suitcase) == packed && !suitcase.FindItem("papers.passport")->Enabled && !available.FindItem("clothes.boots")->Enabled &&
				weight() == L"Suitcase weight 0.48 kg",
			"The packing lists did not load with their disabled rows");

		// Down from the rain jacket passes over the boots, and clicks on the boots and the passport select nothing.
		click(available, "clothes.jacket");
		SendMessageW(available.GetHandle(), WM_KEYDOWN, VK_DOWN, 0);
		expect(available.GetFocusedKey() == "clothes.sweater" && available.GetSelectedKey() == "clothes.sweater", "Down did not skip the boots");
		click(available, "clothes.boots");
		expect(available.GetSelectedKey() != "clothes.boots" && available.GetFocusedKey() != "clothes.boots", "A click selected the boots");
		click(suitcase, "papers.passport");
		expect(suitcase.GetSelectedKey() != "papers.passport", "A click selected the pinned passport");

		// The charger moves above the socks, with an insertion line on the way.
		const auto socks = row(suitcase, "clothes.socks");
		auto source = beginDrag(suitcase, "tech.charger");
		pointer(source, WM_MOUSEMOVE, suitcase, socks.Top + 2);
		expect(lineAt(suitcase, socks.Top), "No insertion line showed above the socks");
		pointer(source, WM_LBUTTONUP, suitcase, socks.Top + 2);
		const std::vector<std::string> reordered{ "papers.passport", "tech.charger", "clothes.socks" };
		expect(GetCapture() != source && keys(suitcase) == reordered && LoggedDetails == L"Phone charger moved to position 2",
			"Dropping the charger above the socks did not move it");

		// The place above the passport is refused: no line, no drop, only the refusal in the log.
		const auto logged = LoggedCount;
		const auto passport = row(suitcase, "papers.passport");
		source = beginDrag(suitcase, "clothes.socks");
		pointer(source, WM_MOUSEMOVE, suitcase, passport.Top + 2);
		expect(
			!lineAt(suitcase, passport.Top) && LoggedDetails == L"Passport and tickets stay on top", "The place above the passport was not refused");
		pointer(source, WM_LBUTTONUP, suitcase, passport.Top + 2);
		expect(keys(suitcase) == reordered && LoggedCount == logged + 1, "A drop above the passport changed the suitcase");

		// Escape ends a drag without a drop and removes the line.
		const auto charger = row(suitcase, "tech.charger");
		source = beginDrag(suitcase, "clothes.socks");
		pointer(source, WM_MOUSEMOVE, suitcase, charger.Top + 2);
		expect(lineAt(suitcase, charger.Top), "No insertion line showed above the charger");
		SendMessageW(source, WM_KEYDOWN, VK_ESCAPE, 1);
		expect(GetCapture() != source && !lineAt(suitcase, charger.Top) && keys(suitcase) == reordered && LoggedCount == logged + 1,
			"Escape did not cancel the drag");

		// The rain jacket goes into the suitcase below the last row and comes back to the clothes from anywhere in the list.
		const auto last = row(suitcase, "clothes.socks");
		source = beginDrag(available, "clothes.jacket");
		pointer(source, WM_MOUSEMOVE, suitcase, last.Top + last.Height - 2);
		expect(lineAt(suitcase, last.Top + last.Height - 1), "No insertion line showed below the last suitcase row");
		pointer(source, WM_LBUTTONUP, suitcase, last.Top + last.Height - 2);
		expect(keys(suitcase).back() == "clothes.jacket" && suitcase.FindItem("clothes.jacket")->GroupKey.empty() &&
				!available.FindItem("clothes.jacket") && LoggedDetails == L"Rain jacket packed" && weight() == L"Suitcase weight 0.93 kg",
			"Dropping the rain jacket did not pack it");
		const auto sweater = row(available, "clothes.sweater");
		source = beginDrag(suitcase, "clothes.jacket");
		pointer(source, WM_MOUSEMOVE, available, sweater.Top + sweater.Height / 2);
		expect(
			!lineAt(available, sweater.Top) && !lineAt(available, sweater.Top + sweater.Height - 1), "The available items showed an insertion line");
		pointer(source, WM_LBUTTONUP, available, sweater.Top + sweater.Height / 2);
		expect(available.FindItem("clothes.jacket")->GroupKey == "clothes" && !suitcase.FindItem("clothes.jacket") &&
				LoggedDetails == L"Rain jacket unpacked" && weight() == L"Suitcase weight 0.48 kg",
			"Dropping the rain jacket on the available items did not unpack it");

		// Files from another program are refused by both lists.
		TExternalDrag files;
		files.OfferFiles({ L"C:\\Harbour Notes\\Cover.png" });
		for (const auto list : { available.GetHandle(), suitcase.GetHandle() })
		{
			expect(files.Enter(list) == DROPEFFECT_NONE && files.Over() == DROPEFFECT_NONE, "A packing list accepted a file");
			files.Leave();
		}

		available.SetItems(storedAvailable);
		suitcase.SetItems(storedSuitcase);
		ShowPackedWeight();
	}

	// Arrow keys on the focused view selector step through the four views, and the native list follows each one.
	void VerifyViews()
	{
		const auto selector = Control<TComboBox>("Views.Example.Options.FilesView").GetHandle();
		// A view change creates the native list again with the new view, so each check reads the current window.
		const auto nativeView = [this]
		{
			return ListView_GetView(Demo<TListView>("Files").GetHandle());
		};
		const auto press = [selector](WPARAM key)
		{
			SendMessageW(selector, WM_KEYDOWN, key, 0);
			SendMessageW(selector, WM_KEYUP, key, 0xC0000001);
		};
		SetFocus(selector);
		for (const auto& [view, expected] :
			{ std::pair{ L"Large icons", LV_VIEW_ICON }, { L"Small icons", LV_VIEW_SMALLICON }, { L"List", LV_VIEW_LIST } })
		{
			press(VK_DOWN);
			if (nativeView() != static_cast<DWORD>(expected) || LoggedDetails != view)
				throw std::logic_error("The view selector did not switch the document view");
		}
		press(VK_HOME);
		if (nativeView() != static_cast<DWORD>(LV_VIEW_DETAILS) || LoggedDetails != L"Report")
			throw std::logic_error("The view selector did not return to the report");
	}

	// With Rename records on, F2 edits the last virtual record. The accepted name comes back through OnData, and an empty name is rejected.
	void VerifyRecordRename()
	{
		const auto list = Demo<TListView>("VirtualReport").GetHandle();
		const auto option = Control<TCheckBox>("Views.Example.Options.Option").GetHandle();
		const auto startEdit = [list]
		{
			SetFocus(list);
			SendMessageW(list, WM_KEYDOWN, VK_F2, 0);
			return ListView_GetEditControl(list);
		};
		const auto rename = [&](const wchar_t* typed)
		{
			const auto edit = startEdit();
			if (!edit)
				throw std::logic_error("F2 did not start renaming the focused record");
			SendMessageW(edit, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(typed));
			SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
			wchar_t text[64]{};
			ListView_GetItemText(list, 99999, 0, text, static_cast<int>(std::size(text)));
			return std::wstring(text);
		};
		SendMessageW(Control<TButton>("Views.Example.Options.LastRecord").GetHandle(), BM_CLICK, 0, 0);
		if (startEdit())
			throw std::logic_error("F2 renamed a record while records are read-only");
		SendMessageW(option, BM_CLICK, 0, 0);
		if (rename(L" Final proof ") != L"Final proof" || LoggedDetails != L"Record 100000 renamed to Final proof")
			throw std::logic_error("Renaming a virtual record did not store the trimmed name");
		if (rename(L"  ") != L"Final proof" || LoggedDetails != L"A record needs a name")
			throw std::logic_error("An empty name replaced the virtual record name");
		if (rename(L"Document 100000") != L"Document 100000")
			throw std::logic_error("Renaming did not restore the virtual record name");
		SendMessageW(option, BM_CLICK, 0, 0);
	}

	// Renames a document as a user does: F2 on the focused row, a typed name and Enter.
	void VerifyRename()
	{
		auto& files = Demo<TListView>("Files");
		const auto list = files.GetHandle();
		const auto rename = [&](const wchar_t* typed)
		{
			files.SetFocusedKey("0");
			SetFocus(list);
			SendMessageW(list, WM_KEYDOWN, VK_F2, 0);
			const auto edit = ListView_GetEditControl(list);
			if (!edit)
				throw std::logic_error("F2 did not start renaming the focused document");
			SendMessageW(edit, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(typed));
			SendMessageW(edit, WM_KEYDOWN, VK_RETURN, 0);
			if (ListView_GetEditControl(list))
				throw std::logic_error("Enter did not finish renaming the document");
			return files.FindItem("0")->Text;
		};
		if (rename(L"  Style guide 2027 ") != L"Style guide 2027" || LoggedDetails != L"Renamed to Style guide 2027")
			throw std::logic_error("Renaming a document did not store the trimmed name");
		if (rename(L"   ") != L"Style guide 2027" || LoggedDetails != L"A document needs a name")
			throw std::logic_error("An empty name replaced the document name");
		if (rename(L"Style guide") != L"Style guide")
			throw std::logic_error("Renaming did not restore the document name");
	}
};
