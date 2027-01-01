class TDragDropPageCheck final : public TDragDropPage
{
public:
	using TDragDropPage::TDragDropPage;

	// The captures show a listed drop with a second drag still over the file list.
	void PrepareCapture() override
	{
		const auto files = Demo<TListView>("Files").GetHandle();
		TExternalDrag drag;
		drag.OfferFiles({ L"C:\\Harbour Notes\\Cover.png", L"C:\\Harbour Notes\\Manuscript\\Chapter 03.docx", L"C:\\Harbour Notes\\Proofs" });
		drag.Enter(files);
		drag.Drop();
		drag.Enter(files);
	}

protected:
	bool OptionApplied() override
	{
		return !Demo<TListView>("Files").AllowDrop && !Demo<TTextEdit>("Text").AllowDrop && !Demo<TListBox>("OpenTasks").AllowDrop &&
			!Demo<TListBox>("DoneTasks").AllowDrop;
	}

	void VerifyExample() override
	{
		VerifyFiles();
		VerifyText();
		VerifyAllowDrop();
		VerifyTasks();
	}

	static void Expect(bool ok, const char* failure)
	{
		if (!ok)
			throw std::logic_error(failure);
	}

	bool Shows(std::wstring_view offered, std::wstring_view answer)
	{
		return Demo<TLabel>("Offered").Caption == offered && Demo<TLabel>("Answer").Caption == answer;
	}

	bool ShowsNothing()
	{
		return Shows(L"Nothing", L"No control under the pointer");
	}

	// Files are listed with their folders. Text and an unknown format are refused, and leaving clears the state.
	void VerifyFiles()
	{
		auto& files = Demo<TListView>("Files");
		TExternalDrag drag;
		drag.OfferFiles({ L"C:\\Harbour Notes\\Cover.png", L"D:\\" });
		const auto logged = LoggedCount;
		Expect(drag.Enter(files.GetHandle()) == DROPEFFECT_COPY && Shows(L"2 files", L"Accepted as a copy"), "The file list did not accept files");
		Expect(drag.Over() == DROPEFFECT_COPY && drag.Over() == DROPEFFECT_COPY && LoggedCount == logged + 1,
			"Moving over the file list changed the answer or was logged");
		drag.Leave();
		Expect(ShowsNothing() && LoggedDetails == L"2 files" && files.GetItemCount() == 0, "Leaving the file list did not clear the state");
		drag.Enter(files.GetHandle());
		Expect(drag.Drop() == DROPEFFECT_COPY && ShowsNothing() && LoggedDetails == L"2 files listed" && files.GetItemCount() == 2,
			"Dropping files did not list them");
		const auto rows = files.GetItems().GetValues();
		Expect(rows[0].Text == L"Cover.png" && rows[0].SubItems[0] == L"C:\\Harbour Notes" && rows[1].Text == L"D:\\",
			"The listed files have wrong names or folders");
		files.SetItems({});

		TExternalDrag text;
		text.OfferText(L"Low tide at noon");
		Expect(text.Enter(files.GetHandle()) == DROPEFFECT_NONE && text.Over() == DROPEFFECT_NONE && Shows(L"Text", L"Refused"),
			"The file list did not refuse text");
		text.Leave();
		TExternalDrag other;
		other.Offer(RegisterClipboardFormatW(L"DCL Gallery sample"), "note", 4);
		Expect(other.Enter(files.GetHandle()) == DROPEFFECT_NONE && Shows(L"Another format", L"Refused"),
			"The file list did not refuse an unknown format");
		other.Leave();
		Expect(ShowsNothing() && files.GetItemCount() == 0, "A refused drag left its state or a row behind");
	}

	void VerifyText()
	{
		auto& field = Demo<TTextEdit>("Text");
		TExternalDrag text;
		text.OfferText(L"Low tide at noon");
		Expect(text.Enter(field.GetHandle()) == DROPEFFECT_COPY && Shows(L"Text", L"Accepted as a copy"), "The text field did not accept text");
		Expect(text.Drop() == DROPEFFECT_COPY && field.GetEditText() == L"Low tide at noon" && ShowsNothing() && LoggedDetails == L"Text shown",
			"Dropping text did not show it");
		field.Caption = L"";
		TExternalDrag files;
		files.OfferFiles({ L"C:\\Harbour Notes\\Cover.png" });
		Expect(files.Enter(field.GetHandle()) == DROPEFFECT_NONE && Shows(L"1 file", L"Refused"), "The text field did not refuse a file");
		files.Leave();
	}

	// Without AllowDrop the controls are not registered with Windows, and a drag inside the program finds no target.
	void VerifyAllowDrop()
	{
		const auto files = Demo<TListView>("Files").GetHandle(), text = Demo<TTextEdit>("Text").GetHandle();
		auto& open = Demo<TListBox>("OpenTasks");
		auto& done = Demo<TListBox>("DoneTasks");
		const auto before = Tasks(open);
		ToggleOption();
		Expect(!TExternalDrag::Receives(files) && !TExternalDrag::Receives(text), "Turning AllowDrop off left a drop target registered");
		BeginDrag(open, 0);
		Pointer(open, WM_MOUSEMOVE, done);
		Expect(Shows(L"Task " + before[0], L"No control under the pointer"), "A list without AllowDrop answered a drag");
		Pointer(open, WM_LBUTTONUP, done);
		Expect(Tasks(open) == before && ShowsNothing(), "A list without AllowDrop took a task");
		ToggleOption();
		Expect(TExternalDrag::Receives(files) && TExternalDrag::Receives(text), "Turning AllowDrop on did not register the drop targets");
	}

	// Presses the button on a task and moves past the drag threshold, as a user does.
	void BeginDrag(TListBox& list, int index)
	{
		const auto window = list.GetHandle();
		RECT row{};
		SendMessageW(window, LB_GETITEMRECT, index, reinterpret_cast<LPARAM>(&row));
		const int x = row.left + 8, y = (row.top + row.bottom) / 2;
		SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
		SendMessageW(window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x + 1, y));
		Expect(ShowsNothing(), "A drag started before the pointer passed the threshold");
		SendMessageW(window, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x + 4 * GetSystemMetricsForDpi(SM_CXDRAG, GetDpiForWindow(window)), y));
		Expect(GetCapture() == window && !ShowsNothing(), "Dragging a task did not start a drag");
	}

	// The source list holds the pointer during a drag, so the messages go to it in its own coordinates.
	static void Pointer(TListBox& source, UINT message, TWinControl& target)
	{
		RECT client{};
		GetClientRect(target.GetHandle(), &client);
		POINT point{ client.right / 2, client.bottom / 2 };
		MapWindowPoints(target.GetHandle(), source.GetHandle(), &point, 1);
		SendMessageW(source.GetHandle(), message, message == WM_MOUSEMOVE ? MK_LBUTTON : 0, MAKELPARAM(point.x, point.y));
	}

	void VerifyTasks()
	{
		auto& open = Demo<TListBox>("OpenTasks");
		auto& done = Demo<TListBox>("DoneTasks");
		const auto storedOpen = Tasks(open), storedDone = Tasks(done);
		const auto name = storedOpen[1];

		// The file list refuses a task, the other list accepts it, and its own list refuses it again.
		BeginDrag(open, 1);
		Pointer(open, WM_MOUSEMOVE, Demo<TListView>("Files"));
		Expect(Shows(L"Task " + name, L"Refused"), "The file list did not refuse a task");
		Pointer(open, WM_MOUSEMOVE, done);
		Expect(Shows(L"Task " + name, L"Accepted as a move"), "The done list did not accept a task");
		Pointer(open, WM_MOUSEMOVE, open);
		Expect(Shows(L"Task " + name, L"Refused"), "The open list accepted its own task");
		Pointer(open, WM_LBUTTONUP, open);
		Expect(
			Tasks(open) == storedOpen && ShowsNothing() && LoggedDetails == name + L" stayed in its list", "A refused task did not stay in its list");

		BeginDrag(open, 1);
		Pointer(open, WM_MOUSEMOVE, done);
		Pointer(open, WM_LBUTTONUP, done);
		Expect(GetCapture() != open.GetHandle() && Tasks(open).size() == storedOpen.size() - 1 && Tasks(done).back() == name && ShowsNothing() &&
				LoggedDetails == name + L" moved" && Demo<TLabel>("Result").Caption == name + L" moved",
			"Dropping a task on the done list did not move it");

		// Escape ends a drag over a list that accepts it.
		BeginDrag(done, static_cast<int>(storedDone.size()));
		Pointer(done, WM_MOUSEMOVE, open);
		Expect(Shows(L"Task " + name, L"Accepted as a move"), "The open list did not accept a done task");
		PostMessageW(done.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 1);
		PostMessageW(done.GetHandle(), WM_KEYUP, VK_ESCAPE, 0xC0000001);
		TApplication(GetContext()).ProcessMessages();
		Expect(GetCapture() != done.GetHandle() && Tasks(done).back() == name && ShowsNothing() && LoggedDetails == name + L" stayed in its list",
			"Escape did not cancel the drag");
		SetTasks(open, storedOpen, std::nullopt);
		SetTasks(done, storedDone, std::nullopt);
	}
};
