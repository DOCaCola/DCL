struct TComboMessageProbe
{
	inline static TComboMessageProbe* Current = nullptr;
	HWND Combo, Editor, Popup;
	HHOOK Hook;
	unsigned Messages = 0, Closes = 0, Sizes = 0;
	int FirstExtent = 0;

	explicit TComboMessageProbe(TComboBox& C)
		: Combo(C.GetHandle())
	{
		COMBOBOXINFO Info{ sizeof(Info) };
		CHECK(GetComboBoxInfo(Combo, &Info));
		Editor = Info.hwndItem;
		Popup = Info.hwndList;
		CHECK(!Current);
		Current = this;
		Hook = SetWindowsHookExW(WH_CALLWNDPROC, Observe, nullptr, GetCurrentThreadId());
		CHECK(Hook);
	}

	~TComboMessageProbe()
	{
		CHECK(UnhookWindowsHookEx(Hook));
		Current = nullptr;
	}

	static LRESULT CALLBACK Observe(int Code, WPARAM W, LPARAM L)
	{
		if (Code >= 0 && Current)
		{
			const auto& M = *reinterpret_cast<CWPSTRUCT*>(L);
			auto& P = *Current;
			if (M.hwnd == P.Combo || M.hwnd == P.Editor || M.hwnd == P.Popup)
				++P.Messages;
			if (M.hwnd == P.Combo && M.message == WM_WINDOWPOSCHANGING)
			{
				const auto& Position = *reinterpret_cast<WINDOWPOS*>(M.lParam);
				if (!(Position.flags & SWP_NOSIZE) && !P.Sizes++)
					P.FirstExtent = Position.cy;
			}
			if (M.message == WM_COMMAND && reinterpret_cast<HWND>(M.lParam) == P.Combo && HIWORD(M.wParam) == CBN_CLOSEUP)
				++P.Closes;
		}
		return CallNextHookEx(nullptr, Code, W, L);
	}
};

void ComboDropDownHeight()
{
	using A = Detail::TComboAccessibilityAccess;
	for (const auto Style : { TComboBoxStyle::DropDownList, TComboBoxStyle::DropDown })
	{
		TFixture F;
		auto& C = F.Add<TComboBox>();
		C.SetStyle(Style);
		C.SetGeometry(TChildGeometry{ { 0, 0 }, 180, std::nullopt });
		const std::array<std::wstring_view, 20> Items{ L"00", L"01", L"02", L"03", L"04", L"05", L"06", L"07", L"08", L"09", L"10", L"11", L"12",
			L"13", L"14", L"15", L"16", L"17", L"18", L"19" };
		C.SetItems(Items, 1);
		unsigned Changes = 0;
		C.GetOnSelectionChange().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++Changes;
			});
		C.GetOnEditChange().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++Changes;
			});
		const auto& Type = TComboBox::StaticClass();
		CHECK(C.GetDropDownSizing() == TComboDropDownSizing::Rows);
		for (const int Invalid : { -1, 2 })
		{
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					C.SetDropDownSizing(static_cast<TComboDropDownSizing>(Invalid));
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "DropDownSizing", std::int64_t{ Invalid } } });
				}));
		}
		F.Realize();
		const auto Parts = A::State(C).Parts;
		const auto Rect = [&]
		{
			RECT R{};
			CHECK(NativeSendMessage(C.GetHandle(), CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&R)));
			return R;
		};
		const auto Inactive = [&](bool Height)
		{
			const auto Before = Rect();
			const auto Window = C.GetHandle();
			const auto Editor = A::State(C).Editor, Popup = A::State(C).Popup;
			unsigned Messages = 0;
			{
				TComboMessageProbe Probe(C);
				if (Height)
					C.SetDropDownCount(12);
				else
					C.SetDropDownHeight(144);
				auto Write = Type.PrepareEdit(
					C, std::array{ TPropertyAssignment{ Height ? "DropDownCount" : "DropDownHeight", std::int64_t{ Height ? 10 : 173 } } });
				CHECK(Write.IsCurrent());
				Write.Apply();
				CHECK(Write.WasPublished());
				Messages = Probe.Messages;
			}
			const auto After = Rect();
			std::printf("COMBO_INACTIVE height_mode=%d messages=%u same_window=%d same_source=%d\n", Height, Messages, C.GetHandle() == Window,
				A::State(C).Editor == Editor && A::State(C).Popup == Popup);
			CHECK(
				Messages == 0 && C.GetHandle() == Window && A::State(C).Editor == Editor && A::State(C).Popup == Popup && EqualRect(&Before, &After));
		};
		Inactive(false);
		CHECK(C.GetDropDownHeight() == 173 && C.GetDropDownSizing() == TComboDropDownSizing::Rows);
		const auto RowsWindow = C.GetHandle();
		const auto RowsSource = A::State(C).Popup;
		if (Style == TComboBoxStyle::DropDown)
			C.SetEditSelection({ 0, 1 });
		C.SetDropDownSizing(TComboDropDownSizing::Height);
		CHECK(C.GetHandle() != RowsWindow && A::State(C).Popup != RowsSource && A::State(C).Parts == Parts &&
			(GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & CBS_NOINTEGRALHEIGHT));
		if (Style == TComboBoxStyle::DropDown)
			CHECK((C.GetEditSelection() == TTextSelection{ 0, 1 }));
		Inactive(true);
		CHECK(C.GetDropDownCount() == 10 && C.GetDropDownSizing() == TComboDropDownSizing::Height);
		for (const int Height : { 144, 187 })
		{
			auto Write = Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "DropDownHeight", std::int64_t{ Height } } });
			Write.Apply();
			const auto R = Rect();
			const auto Closed = C.GetNativeBounds()->Height;
			const auto Expected = Closed + LogicalToPixels(TLogicalSize{ 0, Height }, *C.GetWindowDpi()).Height;
			std::printf("COMBO_HEIGHT style=%d height=%d closed=%d expected=%d actual=%ld\n", static_cast<int>(Style), Height, Closed, Expected,
				R.bottom - R.top);
			CHECK(R.bottom - R.top == Expected && C.GetDropDownHeight() == Height);
		}
		const auto Font = C.GetFont();
		for (const auto PointSize64 : { 960, 1152 })
		{
			C.SetFont(TExplicitFont{ L"Segoe UI", PointSize64, 500, false, false, false });
			const auto R = Rect();
			const auto Expected = C.GetNativeBounds()->Height + LogicalToPixels(TLogicalSize{ 0, 187 }, *C.GetWindowDpi()).Height;
			CHECK(C.GetDropDownSizing() == TComboDropDownSizing::Height && C.GetDropDownHeight() == 187 && R.bottom - R.top == Expected);
		}
		C.SetFont(Font);
		if (Style == TComboBoxStyle::DropDown)
		{
			COMBOBOXINFO Info{ sizeof(Info) };
			CHECK(GetComboBoxInfo(C.GetHandle(), &Info));
			C.SetEditSelection({ 0, 2 });
			NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"draft"));
			C.SetEditSelection({ 1, 3 });
		}
		const auto BeforeChanges = Changes;
		const auto HeightWindow = C.GetHandle();
		const auto HeightSource = A::State(C).Popup;
		auto Mode = Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "DropDownSizing", std::int64_t{ 0 } } });
		Mode.Apply();
		CHECK(Mode.WasPublished() && C.GetHandle() != HeightWindow && A::State(C).Popup != HeightSource && A::State(C).Parts == Parts &&
			!(GetWindowLongPtrW(C.GetHandle(), GWL_STYLE) & CBS_NOINTEGRALHEIGHT) && NativeSendMessage(C.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 10 &&
			C.GetSelectedIndex() == 1 && Changes == BeforeChanges);
		if (Style == TComboBoxStyle::DropDown)
			CHECK((C.GetEditText() == L"draft" && !C.GetCurrentIndex() && C.GetEditSelection() == TTextSelection{ 1, 3 }));
		CHECK(!F.App.GetLastException());
	}
}

void ComboWidthAndLength()
{
	TFixture F;
	auto& C = F.Add<TComboBox>();
	CHECK(C.DropDownWidth == 0 && C.MaxLength == 0);
	C.SetStyle(TComboBoxStyle::DropDown);
	C.AutoComplete = false;
	C.SetText(L"Start");
	C.DropDownWidth = 300;
	C.MaxLength = 3;
	F.Realize();
	const auto Window = C.GetHandle();
	const auto Pixels = MulDiv(300, GetDpiForWindow(Window), 96);
	CHECK(NativeSendMessage(Window, CB_GETDROPPEDWIDTH, 0, 0) == Pixels && C.GetEditText() == L"Start");
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(Window, &Info));
	CHECK(NativeSendMessage(Info.hwndItem, EM_GETLIMITTEXT, 0, 0) == 3);
	C.SetEditSelection({ 0, 5 });
	// An overlong replacement exercises the same native limit without the rejected keystroke's alert.
	NativeSendMessage(Info.hwndItem, WM_CHAR, L'f', 1);
	NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"ile"));
	CHECK(C.GetEditText() == L"fil" && C.GetText() == L"Start");
	C.SetEditSelection({ 1, 2 });
	for (const auto& Setting : { TPropertyAssignment{ "DropDownWidth", std::int64_t{ 0 } }, TPropertyAssignment{ "MaxLength", std::int64_t{ 1 } } })
		TComboBox::StaticClass().PrepareEdit(C, std::array{ Setting }).Apply();
	CHECK(C.GetHandle() == Window && C.GetEditText() == L"fil" && (C.GetEditSelection() == TTextSelection{ 1, 2 }));
	CHECK(NativeSendMessage(Window, CB_GETDROPPEDWIDTH, 0, 0) == C.GetNativeBounds()->Width);
	C.RecreateHandle();
	CHECK(C.GetEditText() == L"fil" && GetComboBoxInfo(C.GetHandle(), &Info));
	CHECK(NativeSendMessage(Info.hwndItem, EM_GETLIMITTEXT, 0, 0) == 1);
	C.MaxLength = 100000;
	CHECK(NativeSendMessage(Info.hwndItem, EM_GETLIMITTEXT, 0, 0) == 100000);
	C.MaxLength = 0;
	CHECK(NativeSendMessage(Info.hwndItem, EM_GETLIMITTEXT, 0, 0) == INT_MAX - 1);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			C.DropDownWidth = -1;
		}));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			C.MaxLength = -1;
		}));
}

void ComboDropDownRows()
{
	TFixture F;
	auto& C = F.Add<TComboBox>();
	C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 180, std::nullopt });
	C.SetStyle(TComboBoxStyle::DropDown);
	const std::array<std::wstring_view, 20> Items{ L"00", L"01", L"02", L"03", L"04", L"05", L"06", L"07", L"08", L"09", L"10", L"11", L"12", L"13",
		L"14", L"15", L"16", L"17", L"18", L"19" };
	C.SetItems(Items, 1);
	unsigned Changes = 0;
	C.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Changes;
		});
	C.GetOnEditChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Changes;
		});
	const auto& Type = TComboBox::StaticClass();
	CHECK(C.GetDropDownCount() == 8 && !C.HandleAllocated());
	for (const int Invalid : { -1, 0, 4097 })
	{
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				C.SetDropDownCount(Invalid);
			}));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "DropDownCount", static_cast<std::int64_t>(Invalid) } });
			}));
		CHECK(C.GetDropDownCount() == 8 && !C.HandleAllocated() && C.GetSelectedIndex() == 1);
	}
	C.SetDropDownCount(4096);
	CHECK(C.GetDropDownCount() == 4096 && !C.HandleAllocated());
	C.SetDropDownCount(1);
	CHECK(C.GetDropDownCount() == 1 && !C.HandleAllocated());
	C.SetDropDownCount(8);
	F.Realize();
	const auto Rect = [&](const char* Phase)
	{
		RECT Value{};
		CHECK(NativeSendMessage(C.GetHandle(), CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&Value)));
		std::printf("COMBO_DROP_ROWS phase=%s configured=%d native=%lld height=%d drop=%ld,%ld,%ld,%ld\n", Phase, C.GetDropDownCount(),
			static_cast<long long>(NativeSendMessage(C.GetHandle(), CB_GETMINVISIBLE, 0, 0)), C.GetDropDownHeight(), Value.left, Value.top,
			Value.right, Value.bottom);
		return Value;
	};
	CHECK(NativeSendMessage(C.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 8);
	const auto DefaultRect = Rect("default");
	for (const int Height : { 144, 187 })
	{
		C.SetDropDownHeight(Height);
		const auto Closed = C.GetNativeBounds()->Height;
		unsigned Sizes = 0;
		int Requested = 0;
		{
			TComboMessageProbe Probe(C);
			C.SetGeometry(TChildGeometry{ { Height == 144 ? 5 : 10, 0 }, Height == 144 ? 181 : 182, std::nullopt });
			Sizes = Probe.Sizes;
			Requested = Probe.FirstExtent;
		}
		const auto Dropped = Rect("rows-geometry");
		std::printf("COMBO_ROWS_EXTENT inactive_height=%d sizes=%u requested=%d closed=%d dropped=%ld\n", Height, Sizes, Requested, Closed,
			Dropped.bottom - Dropped.top);
		CHECK(Sizes && Requested == Closed && Dropped.bottom - Dropped.top == DefaultRect.bottom - DefaultRect.top);
	}
	const auto Window = C.GetHandle();
	C.SetDropDownCount(12);
	CHECK(C.GetHandle() == Window && NativeSendMessage(Window, CB_GETMINVISIBLE, 0, 0) == 12);
	Rect("changed-count");
	C.SetDropDownHeight(144);
	Rect("height144");
	auto Write = Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "DropDownCount", std::int64_t{ 5 } } });
	CHECK(C.GetDropDownCount() == 12 && NativeSendMessage(Window, CB_GETMINVISIBLE, 0, 0) == 12);
	Write.Apply();
	CHECK(Write.WasPublished() && C.GetDropDownCount() == 5 && NativeSendMessage(Window, CB_GETMINVISIBLE, 0, 0) == 5 &&
		C.GetItems() == TStringList(Items) && C.GetSelectedIndex() == 1 && C.GetCurrentIndex() == 1 && C.GetCaption() == L"01" &&
		C.GetEditText() == L"01" && Changes == 0);
	C.SetStyle(TComboBoxStyle::DropDownList);
	CHECK(C.HandleAllocated() && C.GetDropDownCount() == 5 && NativeSendMessage(C.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 5);
	C.ReleaseHandle();
	C.Realize();
	CHECK(C.GetDropDownCount() == 5 && NativeSendMessage(C.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 5 && Changes == 0);
	auto Failed = Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "DropDownCount", std::int64_t{ 6 } } });
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ComboDropCount);
	CHECK(Throws<std::system_error>(
			  [&]
			  {
				  Failed.Apply();
			  }) &&
		Failed.WasPublished() && !C.HandleAllocated() && C.GetDropDownCount() == 6 && C.GetCurrentIndex() == 1 && Changes == 0);
	C.Realize();
	CHECK(C.HandleAllocated() && NativeSendMessage(C.GetHandle(), CB_GETMINVISIBLE, 0, 0) == 6 && C.GetCurrentIndex() == 1 &&
		C.GetSelectedIndex() == 1 && Changes == 0 && !F.App.GetLastException());
	C.ReleaseHandle();
	const auto Before = C.GetItems();
	const std::array Patch{ TPropertyAssignment{ "DropDownCount", std::int64_t{ 9 } }, TPropertyAssignment{ "DropDownSizing", std::int64_t{ 1 } },
		TPropertyAssignment{ "DropDownHeight", std::int64_t{ 187 } } };
	{
		auto Prepared = Type.PrepareEdit(C, Patch);
		Prepared.Apply();

		CHECK(C.GetDropDownCount() == 9 && C.GetDropDownSizing() == TComboDropDownSizing::Height && C.GetDropDownHeight() == 187 &&
			C.GetItems() == Before && Changes == 0);
	}
}

LRESULT CALLBACK CountListMoves(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
{
	if (Message == WM_MOUSEMOVE)
		++*reinterpret_cast<unsigned*>(Data);
	return DefSubclassProc(Window, Message, W, L);
}

// The list is a top-level window outside the form's window tree. The message loop must still
// deliver its pointer input, otherwise a dropped list never sees the outside click that closes it.
void ComboListInput()
{
	TFixture F;
	auto& C = F.Add<TComboBox>();
	F.Realize();
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(C.GetHandle(), &Info));
	CHECK(GetAncestor(Info.hwndList, GA_ROOT) == Info.hwndList);
	unsigned Moves = 0;
	CHECK(SetWindowSubclass(Info.hwndList, CountListMoves, 0xDC1, reinterpret_cast<DWORD_PTR>(&Moves)));
	CHECK(PostMessageW(Info.hwndList, WM_MOUSEMOVE, 0, MAKELPARAM(2, 2)));
	int Quit = 0;
	MSG Pending{};
	while (PeekMessageW(&Pending, nullptr, 0, 0, PM_NOREMOVE))
		CHECK(Detail::TFormTestAccess::DeliverQueuedMessage(*F.Form, Quit));
	CHECK(RemoveWindowSubclass(Info.hwndList, CountListMoves, 0xDC1));
	std::printf("COMBO_LIST_INPUT moves=%u\n", Moves);
	CHECK(Moves == 1 && !F.App.GetLastException());
}

void ComboCompletion()
{
	TFixture F;
	auto& List = F.Add<TComboBox>();
	auto& Edit = F.Add<TComboBox>();
	Edit.Style = TComboBoxStyle::DropDown;
	const std::array<std::wstring_view, 7> Items{ L"Spain", L"Sweden", L"Switzerland", L"Tunisia", L"Türkiye", L"Wales", L"South Africa" };
	List.SetItems(Items);
	Edit.SetItems(Items);
	unsigned Choices = 0, Edits = 0;
	for (auto* C : { &List, &Edit })
	{
		CHECK(C->AutoComplete && C->AutoCompleteDelay == 500);
		C->GetOnSelectionChange().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++Choices;
			});
	}
	Edit.GetOnEditChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Edits;
		});
	F.Realize();
	const auto Type = [](HWND W, std::wstring_view Text)
	{
		for (auto Key : Text)
			NativeSendMessage(W, WM_CHAR, Key, 1);
	};
	const auto Window = List.GetHandle();
	Type(Window, L"sW");
	CHECK(List.GetCurrentIndex() == 1 && List.GetEditText() == L"Sweden" && Choices == 2 && !List.GetSelectedIndex());
	Type(Window, L"e");
	CHECK(Choices == 2);
	Type(Window, L"\bi");
	CHECK(List.GetCurrentIndex() == 2 && Choices == 3);
	List.SetSelectedIndex({});
	Type(Window, L"Tü");
	CHECK(List.GetCurrentIndex() == 4 && Choices == 5 && NativeSendMessage(Window, CB_GETCURSEL, 0, 0) == 4);
	List.AutoCompleteDelay = 0;
	Type(Window, L"Sw");
	CHECK(List.GetCurrentIndex() == 5 && Choices == 7);
	List.AutoCompleteDelay = 500;
	List.AutoComplete = false;
	Type(Window, L"Sw");
	CHECK(List.GetCurrentIndex() == 5 && Choices == 9);
	for (const auto& Change :
		std::array{ TPropertyAssignment{ "AutoComplete", true }, TPropertyAssignment{ "AutoCompleteDelay", std::int64_t{ 750 } } })
	{
		auto Prepared = TComboBox::StaticClass().PrepareEdit(List, std::span(&Change, 1));
		Prepared.Apply();
		CHECK(Prepared.WasPublished());
	}
	CHECK(List.AutoComplete && List.AutoCompleteDelay == 750 && List.GetHandle() == Window);
	List.GetOnKeyPress().BindRuntime(*F.Form,
		[](TComponent&, TKeyPressArgs& Args)
		{
			if (Args.Character == L'x')
				Args.Character = 0;
			else if (Args.Character == L'y')
				Args.Character = L'w';
		});
	Type(Window, L"Sxy");
	CHECK(List.GetCurrentIndex() == 1 && Choices == 11);
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(Edit.GetHandle(), &Info));
	const auto Field = Info.hwndItem;
	Choices = 0;
	Type(Field, L"sw");
	CHECK((Edit.GetEditText() == L"sweden" && Edit.GetCurrentIndex() == 1 && Edit.GetEditSelection() == TTextSelection{ 2, 6 } && Choices == 2 &&
		Edits == 0));
	Type(Field, L"\b");
	CHECK((Edit.GetEditText() == L"sw" && !Edit.GetCurrentIndex() && Edit.GetEditSelection() == TTextSelection{ 2, 2 } && Edits == 1));
	Type(Field, L"\bo");
	CHECK(Edit.GetEditText() == L"south Africa" && Edit.GetCurrentIndex() == 6 && Choices == 3 && Edits == 2);
	Edit.SetEditSelection({ 1, 2 });
	Type(Field, L"O");
	CHECK(Edit.GetEditText() == L"sOuth Africa" && Choices == 3);
	Type(Field, L"x");
	CHECK(Edit.GetEditText() == L"sOuth Africax" && !Edit.GetCurrentIndex() && Edits == 3);
	CHECK(!F.App.GetLastException());
}

int ComboDropDownEvents()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& C = Form->Create<TComboBox>();
	C.Parent = Form.get();
	C.Style = TComboBoxStyle::DropDown;
	C.SetText(L"saved");
	int Opens = 0, Accepts = 0, Cancels = 0, Changes = 0;
	C.GetOnDropDown().BindRuntime(*Form,
		[&](TComponent& Sender)
		{
			CHECK(&Sender == &C);
			if (++Opens == 1)
				C.SetItems(std::array<std::wstring_view, 2>{ L"Paris", L"Rome" });
			if (Opens == 4)
				C.SetDroppedDown(false);
		});
	C.GetOnCloseUp().BindRuntime(*Form,
		[&](TComponent& Sender, bool Accepted)
		{
			CHECK(&Sender == &C);
			++(Accepted ? Accepts : Cancels);
		});
	C.GetOnSelectionChange().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Changes;
		});
	Form->Show(SW_SHOWNORMAL);
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(C.GetHandle(), &Info));
	NativeSendMessage(Info.hwndItem, EM_SETSEL, 0, -1);
	NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"draft"));
	CHECK(C.GetEditText() == L"draft" && C.GetText() == L"saved");
	C.SetDroppedDown(true);
	CHECK(C.GetDroppedDown() && Opens == 1 && C.GetItemCount() == 2);
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_ESCAPE, 1);
	CHECK(!C.GetDroppedDown() && Cancels == 1 && !Accepts && !Changes);
	CHECK(C.GetEditText() == L"draft" && C.GetText() == L"saved");
	C.SetDroppedDown(true);
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_DOWN, 1);
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(!C.GetDroppedDown() && Opens == 2 && Cancels == 1 && Accepts == 1 && Changes == 1 && C.GetCurrentIndex() == 0);
	C.SetDroppedDown(true);
	NativeSendMessage(C.GetHandle(), WM_KEYDOWN, VK_RETURN, 1);
	CHECK(Opens == 3 && Accepts == 2 && Changes == 1);
	CHECK(C.GetEditText() == L"Paris" && C.GetText() == L"saved");
	C.SetDroppedDown(true);
	MSG Message{};
	while (PeekMessageW(&Message, C.GetHandle(), CB_SHOWDROPDOWN, CB_SHOWDROPDOWN, PM_REMOVE))
		DispatchMessageW(&Message);
	CHECK(!C.GetDroppedDown() && Opens == 4 && Cancels == 2 && Accepts == 2 && Changes == 1 && !App.GetLastException());
	C.SetItems(std::array<std::wstring_view, 1>{ L"Berlin" });
	CHECK(!C.GetCurrentIndex() && C.GetEditText() == L"Paris" && C.GetText() == L"saved");
	C.SetDroppedDown(true);
	C.SetText(L"updated");
	CHECK(!C.GetDroppedDown() && Opens == 5 && Cancels == 3 && Accepts == 2 && Changes == 1);
	return 0;
}

void ComboConfiguration()
{
	CHECK(OnPrivateDesktop(ComboDropDownEvents) == 0);
	ComboCompletion();
	ComboListInput();
	ComboWidthAndLength();
	ComboDropDownRows();
	ComboDropDownHeight();
	TFixture F;
	auto& C = F.Add<TComboBox>();
	C.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 80, std::nullopt });
	C.SetStyle(TComboBoxStyle::DropDown);
	const std::array<std::wstring_view, 3> Labels{ L"first", L"second", L"" };
	C.SetItems(Labels, 0);
	const auto Retained = C.GetItems();
	CHECK(Retained.GetItem(1) == L"second");
	unsigned Events = 0;
	C.GetOnEditChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Events;
		});
	C.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Events;
		});
	F.Realize();
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(C.GetHandle(), &Info));
	C.SetEditSelection({ 0, 5 });
	NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"draft"));
	C.SetEditSelection({ 1, 3 });
	const auto Window = C.GetHandle();
	const auto Count = Events;
	const auto& Type = TComboBox::StaticClass();
	std::vector<TPropertyAssignment> Config(0);
	const auto Defaults = Type.PreparePersistentValues();
	for (const auto& V : Defaults.GetValues())
		Config.emplace_back(V.Name, Type.FindProperty(V.Name)->Get(C));
	Type.PreparePersistentValues(Config).Apply(C);
	CHECK((C.GetHandle() == Window && C.GetEditText() == L"draft" && !C.GetCurrentIndex() && C.GetText() == L"first" && C.GetSelectedIndex() == 0 &&
		C.GetEditSelection() == TTextSelection{ 1, 3 } && Events == Count));
	C.SetItems(std::array<std::wstring_view, 1>{ L"replacement" });
	CHECK((!C.GetSelectedIndex() && !C.GetCurrentIndex() && C.GetText() == L"first" && C.GetEditText() == L"draft" &&
		C.GetEditSelection() == TTextSelection{ 1, 3 } && Events == Count));
	auto Rows = Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "Items", TStringList(Labels) } });
	Rows.Apply();
	CHECK(Rows.WasPublished() && C.GetEditText() == L"draft" && C.GetText() == L"first" && !C.GetCurrentIndex());
	C.SetDropDownHeight(180);
	CHECK((C.GetHandle() == Window && C.GetEditText() == L"draft" && C.GetEditSelection() == TTextSelection{ 1, 3 } && Events == Count));
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			C.SetStyle(TComboBoxStyle::DropDownList);
		}));
	CHECK(C.GetStyle() == TComboBoxStyle::DropDown && C.GetHandle() == Window && C.GetEditText() == L"draft");
	C.SetItems(Labels, 0);
	CHECK(C.GetCurrentIndex() == 0 && C.GetSelectedIndex() == 0 && C.GetEditText() == L"first" && Events == Count);
	NativeSendMessage(C.GetHandle(), CB_SETCURSEL, 1, 0);
	NativeSendMessage(F.Form->GetHandle(), WM_COMMAND, MAKEWPARAM(C.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(C.GetHandle()));
	CHECK(C.GetCurrentIndex() == 1 && C.GetSelectedIndex() == 0 && C.GetText() == L"first" && C.GetEditText() == L"second");
	const auto SelectionEvents = Events;
	C.SetStyle(TComboBoxStyle::DropDownList);
	CHECK(C.HandleAllocated() && !IsWindow(Window) && C.GetCurrentIndex() == 1 && C.GetSelectedIndex() == 0 && C.GetEditText() == L"second" &&
		C.GetText() == L"first" && Events == SelectionEvents);
	C.SetStyle(TComboBoxStyle::DropDown);
	C.SetSelectedIndex(2);
	CHECK(C.GetCurrentIndex() == 2 && C.GetText().empty() && C.GetSelectedIndex() == 2);
	const auto Before = C.GetItems();
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			C.SetItems(std::array<std::wstring_view, 1>{ L"bad\nline" });
		}));
	CHECK(C.GetItems() == Before && C.HandleAllocated());
	const auto Logical = Type.PreparePersistentPatch(Config,
		std::array<TPropertyAssignment, 2>{
			{ { "Items", TStringList(std::array<std::wstring_view, 1>{ L"new" }) }, { "SelectedIndex", std::int64_t{ 0 } } } });
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
	CHECK(Throws<std::system_error>(
		[&]
		{
			Logical.Apply(C);
		}));
	CHECK(!C.HandleAllocated() && C.GetItemCount() == 1 && C.GetItem(0) == L"new" && C.GetSelectedIndex() == 0 && C.GetText() == L"new" &&
		Retained.GetItem(1) == L"second");
	C.Realize();
	CHECK(C.HandleAllocated() && C.GetEditText() == L"new" && !F.App.GetLastException());
	auto& Small = F.Add<TComboBox>();
	Small.SetGeometry(Dcl::TChildGeometry{ { 100, 0 }, 80, std::nullopt });
	Small.Realize();
	CHECK(Small.HandleAllocated() && !std::get<Dcl::TChildGeometry>(Small.GetGeometry()).Height && Small.GetNativeBounds().value().Height > 1 &&
		!F.App.GetLastException());
	const auto Measured = Small.GetNativeBounds().value().Height;
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			Small.SetGeometry(Dcl::TChildGeometry{ { 100, 0 }, 80, 340 });
		}));
	CHECK(!std::get<Dcl::TChildGeometry>(Small.GetGeometry()).Height && Small.GetNativeBounds().value().Height == Measured &&
		!F.App.GetLastException());
	auto BoundsWrite = Small.StaticClass().PrepareEdit(
		Small, std::array{ TPropertyAssignment{ "Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { 95, 5 }, 130, std::nullopt } } } });
	BoundsWrite.Apply();
	const auto ExpectedSmall = NativeBounds(Small, { 95, 5, 130, 0 });
	CHECK(BoundsWrite.WasPublished() && Small.GetGeometry() == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 95, 5 }, 130, std::nullopt }) &&
		Small.GetNativeBounds().value().Left == ExpectedSmall.Left && Small.GetNativeBounds().value().Top == ExpectedSmall.Top &&
		Small.GetNativeBounds().value().Width == ExpectedSmall.Width && Small.GetNativeBounds().value().Height == Measured);
	auto ThroughBase =
		GetBuiltinFormComponents()
			->Describe(static_cast<TControl&>(Small))
			.PrepareEdit(
				Small, std::array{ TPropertyAssignment{ "Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { 95, 5 }, 140, std::nullopt } } } });
	ThroughBase.Apply();
	CHECK(ThroughBase.WasPublished() && std::get<Dcl::TChildGeometry>(Small.GetGeometry()).Width.value() == 140 &&
		!std::get<Dcl::TChildGeometry>(Small.GetGeometry()).Height && Small.GetNativeBounds().value().Height == Measured);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			GetBuiltinFormComponents()
				->Describe(static_cast<TControl&>(Small))
				.PrepareEdit(
					Small, std::array{ TPropertyAssignment{ "Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { 95, 5 }, 140, 20 } } } });
		}));
	const auto QuietEvents = Events;
	const TStringList PreparedItems(std::array<std::wstring_view, 2>{ L"prepared", L"tail" });
	auto Prepared =
		Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "Items", PreparedItems }, TPropertyAssignment{ "SelectedIndex", std::int64_t{ 1 } } });
	CHECK(C.GetItemCount() == 1 && C.GetText() == L"new" && NativeSendMessage(C.GetHandle(), CB_GETCOUNT, 0, 0) == 1);
	Prepared.Apply();
	CHECK(Prepared.WasPublished() && C.GetItems() == PreparedItems && C.GetSelectedIndex() == 1 && C.GetCurrentIndex() == 1 &&
		C.GetText() == L"tail" && C.GetEditText() == L"tail" && NativeSendMessage(C.GetHandle(), CB_GETCOUNT, 0, 0) == 2 &&
		NativeSendMessage(C.GetHandle(), CB_GETCURSEL, 0, 0) == 1 && Events == QuietEvents);
	C.SetDropDownSizing(TComboDropDownSizing::Height);
	auto DraftChanged = Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "DropDownHeight", std::int64_t{ 230 } } });
	CHECK(GetComboBoxInfo(C.GetHandle(), &Info));
	C.SetEditSelection({ 0, 4 });
	NativeSendMessage(Info.hwndItem, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"user draft"));
	CHECK(!DraftChanged.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				DraftChanged.Apply();
			}) &&
		!DraftChanged.WasPublished() && C.GetDropDownHeight() != 230 && C.GetEditText() == L"user draft");
	C.SetSelectedIndex(0);
	C.SetEditSelection({ 0, 0 });
	auto CaretChanged = Type.PrepareEdit(C, std::array{ TPropertyAssignment{ "DropDownHeight", std::int64_t{ 231 } } });
	NativeSendMessage(Info.hwndItem, EM_SETSEL, 1, 2);
	CHECK(!CaretChanged.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				CaretChanged.Apply();
			}) &&
		C.GetDropDownHeight() != 231);
	const auto BeforeStyleEvents = Events;
	auto StyleWrite = Type.PrepareEdit(
		C, std::array{ TPropertyAssignment{ "Style", std::int64_t{ 0 } }, TPropertyAssignment{ "SelectedIndex", std::int64_t{ 1 } } });
	StyleWrite.Apply();
	CHECK(StyleWrite.WasPublished() && C.HandleAllocated() && C.GetStyle() == TComboBoxStyle::DropDownList && C.GetSelectedIndex() == 1 &&
		C.GetCurrentIndex() == 1 && C.GetText() == L"tail" && C.GetEditText() == L"tail" &&
		NativeSendMessage(C.GetHandle(), CB_GETCURSEL, 0, 0) == 1 && Events == BeforeStyleEvents);
	auto ProjectionFailure = Type.PrepareEdit(C,
		std::array{ TPropertyAssignment{ "Items", TStringList(std::array<std::wstring_view, 1>{ L"committed" }) },
			TPropertyAssignment{ "SelectedIndex", std::int64_t{ 0 } } });
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::AddRow);
	CHECK(Throws<std::system_error>(
			  [&]
			  {
				  ProjectionFailure.Apply();
			  }) &&
		ProjectionFailure.WasPublished() && !C.HandleAllocated() && C.GetItemCount() == 1 && C.GetText() == L"committed" &&
		C.GetSelectedIndex() == 0);
	C.Realize();
	CHECK(C.HandleAllocated() && C.GetEditText() == L"committed" && !F.App.GetLastException());
	std::printf(
		"PREPARED_COMBO group_atomic=1 draft_and_caret_stale=1 style_projection=1 quiet=1 failure_keeps_publication=1 retired_projection=1\n");
}

struct TComboReentry
{
	TComboBox& Combo;
	bool Called = false;

	static LRESULT CALLBACK Procedure(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		const auto Result = DefSubclassProc(Window, M, W, L);
		auto& Probe = *reinterpret_cast<TComboReentry*>(Data);
		if (M == CB_ADDSTRING && !Probe.Called)
		{
			Probe.Called = true;
			Probe.Combo.SetText(L"newer");
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Procedure, Id);
		return Result;
	}
};

using ItemsAccess = Detail::TStringListDialogAccess;
std::function<void(TStringListDialog&)> ModalItemsActor;

void EditItems(TPropertyGrid& Grid, const std::function<void(TStringListDialog&)>& Actor)
{
	ModalItemsActor = Actor;
	ItemsAccess::Opened(+[](TStringListDialog& D)
		{
			TModalCompletion Completion(D);
			ModalItemsActor(D);
		});
	CHECK(Grid.BeginEdit());
	ModalItemsActor = {};
	CHECK(!Grid.HasPendingEdit());
}

void ReplaceItems(TStringListDialog& D, std::wstring_view Value)
{
	auto& Text = ItemsAccess::Text(D);
	NativeSendMessage(Text.GetHandle(), EM_SETSEL, 0, -1);
	const std::wstring Owned(Value);
	NativeSendMessage(Text.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Owned.c_str()));
}

void ItemsOK(TStringListDialog& D)
{
	NativeSendMessage(ItemsAccess::Ok(D).GetHandle(), BM_CLICK, 0, 0);
}

void ItemsCancel(TStringListDialog& D)
{
	NativeSendMessage(ItemsAccess::Cancel(D).GetHandle(), BM_CLICK, 0, 0);
}

void StringListGrid(TFixture& F, TGrid& Grid)
{
	Grid.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 300, 240 });
	TPropertyGridRow Row;
	Row.Key = "Labels";
	Row.Name = L"Labels";
	Row.Editor = TPropertyEditorKind::Dialog;
	std::get<TStringList>(Row.DialogValue) = TStringList(std::array<std::wstring_view, 3>{ L"duplicate", L"", L"duplicate" });
	Row.Value = L"3 items";
	Grid.SetRows(std::array{ Row });
	const auto Before = Grid.Accepted;
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			RECT DialogClient{}, TextRect{};
			CHECK(GetClientRect(D.GetHandle(), &DialogClient));
			CHECK(GetWindowRect(ItemsAccess::Text(D).GetHandle(), &TextRect));
			SetLastError(0);
			const auto Mapped = MapWindowPoints(HWND_DESKTOP, D.GetHandle(), reinterpret_cast<POINT*>(&TextRect), 2);
			CHECK(Mapped || !GetLastError());
			CHECK(!IsWindowVisible(D.GetHandle()) && TextRect.left == 12 && TextRect.top == 86 && TextRect.right == DialogClient.right - 12 &&
				TextRect.bottom == DialogClient.bottom - 52);
			const auto DialogWindow = D.GetHandle(), TextWindow = ItemsAccess::Text(D).GetHandle();
			D.Realize();
			CHECK(D.GetHandle() == DialogWindow);
			CHECK(ItemsAccess::Text(D).GetHandle() == TextWindow);
			CHECK(ItemsAccess::Text(D).GetMaxLength() == INT_MAX &&
				ItemsAccess::Text(D).GetEditText() == SerializeStringListLines(std::get<TStringList>(Row.DialogValue)));
			CHECK(!IsWindowVisible(D.GetHandle()) && !IsWindowEnabled(F.Form->GetHandle()) && F.Form->GetEnabled());
			CHECK(Grid.HasPendingEdit() && !Grid.AcceptEdit(TPropertyAcceptCause::Focus));
			ReplaceItems(D, L"duplicate\r\n\r\ntail\r\nduplicate\r\n");
			ItemsOK(D);
		});
	CHECK(Grid.Accepted == Before + 1 && std::get<TStringList>(Grid.FindRow("Labels")->DialogValue).GetCount() == 4 &&
		std::get<TStringList>(Grid.FindRow("Labels")->DialogValue).GetItem(2) == L"tail");
	CHECK(IsWindowEnabled(F.Form->GetHandle()));
	Row.Mixed = true;
	Grid.SetRows(std::array{ Row });
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			CHECK(!ItemsAccess::Ok(D).GetEnabled());
			ItemsCancel(D);
		});
	CHECK(Grid.Accepted == Before + 1 && Grid.FindRow("Labels")->Mixed);
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			NativeSendMessage(ItemsAccess::Clear(D).GetHandle(), BM_CLICK, 0, 0);
			ItemsOK(D);
		});
	CHECK(
		Grid.Accepted == Before + 2 && std::get<TStringList>(Grid.FindRow("Labels")->DialogValue).GetCount() == 0 && !Grid.FindRow("Labels")->Mixed);
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			ReplaceItems(D, L"draft\r\n");
			ItemsCancel(D);
		});
	CHECK(std::get<TStringList>(Grid.FindRow("Labels")->DialogValue).GetCount() == 0 && Grid.Accepted == Before + 2);
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			ReplaceItems(D, L"draft\r\n");
			auto& T = ItemsAccess::Text(D);
			NativeSendMessage(T.GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0);
			ItemsOK(D);
			CHECK(Grid.HasPendingEdit() && !ItemsAccess::Ok(D).GetEnabled());
			NativeSendMessage(T.GetHandle(), WM_IME_ENDCOMPOSITION, 0, 0);
			ItemsCancel(D);
		});
	Row.Mixed = false;
	std::get<TStringList>(Row.DialogValue) = TStringList(std::array<std::wstring_view, 1>{ L"line\nbreak" });
	Grid.SetRows(std::array{ Row });
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			CHECK(ItemsAccess::Text(D).GetReadOnly() && !ItemsAccess::Ok(D).GetEnabled() &&
				ItemsAccess::Status(D).find(L"Item 1") != std::wstring_view::npos);
			ItemsCancel(D);
		});
	CHECK(std::get<TStringList>(Grid.FindRow("Labels")->DialogValue) == std::get<TStringList>(Row.DialogValue));
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			NativeSendMessage(ItemsAccess::Clear(D).GetHandle(), BM_CLICK, 0, 0);
			ItemsOK(D);
		});
	CHECK(std::get<TStringList>(Grid.FindRow("Labels")->DialogValue).GetCount() == 0);
	std::get<TStringList>(Row.DialogValue) = TStringList{};
	Grid.SetRows(std::array{ Row });
	const auto RefusedBefore = Grid.Accepted;
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			ReplaceItems(D, std::wstring(32768, L'x'));
			CHECK(ItemsAccess::Ok(D).GetEnabled() && !ItemsAccess::Error(D));
			ReplaceItems(D, L"refused");
			Grid.RefuseStrings = true;
			ItemsOK(D);
			CHECK(Grid.HasPendingEdit() && ItemsAccess::Text(D).GetEditText() == L"refused" &&
				ItemsAccess::Status(D) == L"Candidate refused by the property validator." && Grid.Accepted == RefusedBefore);
			Grid.RefuseStrings = false;
			ItemsOK(D);
		});
	CHECK(Grid.Accepted == RefusedBefore + 1 && std::get<TStringList>(Grid.FindRow("Labels")->DialogValue).GetItem(0) == L"refused");
	std::vector<std::wstring> Owned(4097);
	for (unsigned I = 0; I < 8; ++I)
		Owned[I] = std::wstring(32767, L'x');
	Owned[8] = std::wstring(8, L'x');
	std::vector<std::wstring_view> Views;
	for (const auto& V : Owned)
		Views.push_back(V);
	std::get<TStringList>(Row.DialogValue) = TStringList(Views);
	Grid.SetRows(std::array{ Row });
	auto& BoundCombo = F.Form->Create<TComboBox>();
	BoundCombo.SetItems(Views);
	Grid.SetTarget(TComponentRef<TComponent>(BoundCombo));
	CHECK(Grid.SelectRow("property:Items"));
	const auto MaxBefore = Grid.Accepted;
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			const auto Text = ItemsAccess::Text(D).GetEditText();
			CHECK(Text.size() == 270338 && ParseStringListLines(Text) == std::get<TStringList>(Row.DialogValue));
			CHECK(NativeSendMessage(ItemsAccess::Text(D).GetHandle(), EM_GETLIMITTEXT, 0, 0) == INT_MAX);
			ItemsOK(D);
		});
	CHECK(Grid.Accepted == MaxBefore && std::get<TStringList>(Grid.FindRow("property:Items")->DialogValue) == std::get<TStringList>(Row.DialogValue));
	CHECK(BoundCombo.GetItems() == std::get<TStringList>(Row.DialogValue) && !BoundCombo.HandleAllocated());
	Grid.SetTarget({});
	Grid.SetRows(std::array{ Row });
	std::printf("BOUND_GRID_STRING_DIALOG maximum_value=1 noop=1 prepared_override_bypassed=1 no_extra_opening=1\n");
	CHECK(ParseStringListLines(L"\r\n\r\n").GetCount() == 2 && ParseStringListLines(L"a\r\n").GetCount() == 1);
	CHECK(ParseStringListLines(std::wstring(32768, L'x')).GetItem(0).size() == 32768);
	CHECK(ParseStringListLines(std::wstring(4097, L'\n')).GetCount() == 4097);
	CHECK(!F.App.GetLastException());
}

void StringListFocus(TFixture& F, TPropertyGrid& Grid, bool Active)
{
	(void)Active;
	TPropertyGridRow Row;
	Row.Key = "FocusItems";
	Row.Name = L"Focus items";
	Row.Editor = TPropertyEditorKind::Dialog;
	std::get<TStringList>(Row.DialogValue) = TStringList(std::array<std::wstring_view, 1>{ L"old" });
	Row.Value = L"1 item";
	Grid.SetRows(std::array{ Row });
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			ReplaceItems(D, L"new\r\n");
			NativeSendMessage(ItemsAccess::Text(D).GetHandle(), WM_KILLFOCUS, reinterpret_cast<WPARAM>(F.Form->GetHandle()), 0);
			MSG M{};
			if (PeekMessageW(&M, Grid.GetHandle(), WM_APP + 0x4E0, WM_APP + 0x4E0, PM_REMOVE))
				DispatchMessageW(&M);
			CHECK(Grid.HasPendingEdit() && std::get<TStringList>(Grid.FindRow("FocusItems")->DialogValue) == std::get<TStringList>(Row.DialogValue));
			ItemsCancel(D);
		});
	CHECK(std::get<TStringList>(Grid.FindRow("FocusItems")->DialogValue) == std::get<TStringList>(Row.DialogValue) && !F.App.GetLastException());
}

void StringListLifecycle(TFixture& F)
{
	auto& Grid = F.Add<TGrid>();
	Grid.SetPropertySort(TPropertySort::Unsorted);
	TPropertyGridRow Row;
	Row.Key = "Items";
	Row.Name = L"Items";
	Row.Editor = TPropertyEditorKind::Dialog;
	std::get<TStringList>(Row.DialogValue) = TStringList(std::array<std::wstring_view, 1>{ L"old" });
	Grid.SetRows(std::array{ Row });
	F.Realize();
	HWND DialogWindow = nullptr;
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			DialogWindow = D.GetHandle();
			ReplaceItems(D, L"obsolete\r\n");
			auto New = Row;
			std::get<TStringList>(New.DialogValue) = TStringList(std::array<std::wstring_view, 1>{ L"newer" });
			Grid.SetRows(std::array{ New });
		});
	CHECK(!IsWindow(DialogWindow) && std::get<TStringList>(Grid.FindRow("Items")->DialogValue).GetItem(0) == L"newer" &&
		IsWindowEnabled(F.Form->GetHandle()));
	EditItems(Grid,
		[&](TStringListDialog& D)
		{
			DialogWindow = D.GetHandle();
			Grid.RecreateHandle();
		});
	CHECK(!IsWindow(DialogWindow) && !Grid.HasPendingEdit() && std::get<TStringList>(Grid.FindRow("Items")->DialogValue).GetItem(0) == L"newer");
	F.Form->Erase(Grid);
	CHECK(!F.App.GetLastException());
}
