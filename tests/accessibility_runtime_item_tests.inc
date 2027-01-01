struct TAccessibleDisconnectionGuard
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static A::TObserver Previous = nullptr;
	inline static std::atomic<unsigned> Depth = 0, Forbidden = 0;

	TAccessibleDisconnectionGuard()
	{
		Depth = 0;
		Forbidden = 0;
		Previous = A::Observe(Observe);
	}

	~TAccessibleDisconnectionGuard()
	{
		A::Observe(Previous);
		CHECK(Depth == 0 && Forbidden == 0);
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		const std::string_view Event(O.Event);
		if (Event == "window-disconnect-begin")
			++Depth;
		if (Depth && (Event == "provider-created" || Event == "automation-raise" || Event == "property-raise" || Event == "structure-raise"))
			++Forbidden;
		if (Event == "window-disconnect-end")
			--Depth;
		if (Previous)
			Previous(O);
	}
};

struct TAccessibilityExternalResult
{
	std::string Output;
	DWORD Exit;
};

TAccessibilityExternalResult AccessibilityExternalProcess(std::wstring_view Arguments, const std::function<void()>& Serve = {})
{
	struct THandles
	{
		HANDLE Output = nullptr, Read = nullptr, Input = INVALID_HANDLE_VALUE, Process = nullptr;

		~THandles()
		{
			if (Process)
				CloseHandle(Process);
			if (Input != INVALID_HANDLE_VALUE)
				CloseHandle(Input);
			if (Read)
				CloseHandle(Read);
			if (Output)
				CloseHandle(Output);
		}
	} Handles;

	SECURITY_ATTRIBUTES Security{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
	if (!CreatePipe(&Handles.Read, &Handles.Output, &Security, 0) || !SetHandleInformation(Handles.Read, HANDLE_FLAG_INHERIT, 0))
		throw std::runtime_error("External identity output pipe creation failed.");
	Handles.Input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &Security, OPEN_EXISTING, 0, nullptr);
	if (Handles.Input == INVALID_HANDLE_VALUE)
		throw std::runtime_error("External identity stdin creation failed.");
	std::array<wchar_t, 32768> Path{};
	const auto Length = GetModuleFileNameW(nullptr, Path.data(), static_cast<DWORD>(Path.size()));
	if (!Length || Length >= Path.size())
		throw std::runtime_error("Identity client executable path unavailable.");
	const std::wstring Executable(Path.data(), Length);
	auto Command = L"\"" + Executable + L"\" " + std::wstring(Arguments);
	// The client runs on the desktop of this thread, where the window it reads lives.
	const auto ObjectName = [](HANDLE Object)
	{
		std::array<wchar_t, 256> Name{};
		if (!GetUserObjectInformationW(Object, UOI_NAME, Name.data(), static_cast<DWORD>(sizeof(Name)), nullptr))
			throw std::runtime_error("Identity client desktop name unavailable.");
		return std::wstring(Name.data());
	};
	auto Desktop = ObjectName(GetProcessWindowStation()) + L"\\" + ObjectName(GetThreadDesktop(GetCurrentThreadId()));
	STARTUPINFOW Startup{};
	Startup.cb = sizeof(Startup);
	Startup.dwFlags = STARTF_USESTDHANDLES;
	Startup.lpDesktop = Desktop.data();
	Startup.hStdInput = Handles.Input;
	Startup.hStdOutput = Handles.Output;
	Startup.hStdError = Handles.Output;
	PROCESS_INFORMATION Info{};
	if (!CreateProcessW(Executable.c_str(), Command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &Startup, &Info))
	{
		throw std::runtime_error("External identity client creation failed.");
	}
	Handles.Process = Info.hProcess;
	CloseHandle(Info.hThread);
	CloseHandle(Handles.Output);
	Handles.Output = nullptr;

	struct TReader
	{
		std::thread Worker;
		HANDLE Process;

		~TReader()
		{
			if (Worker.joinable())
			{
				TerminateProcess(Process, 2);
				Worker.join();
			}
		}
	} Reader{ {}, Handles.Process };

	std::string Output;
	std::exception_ptr ReadException;
	DWORD ReadError = ERROR_SUCCESS;
	Reader.Worker = std::thread(
		[&]
		{
			try
			{
				std::array<char, 4096> Buffer{};
				for (;;)
				{
					DWORD Count = 0;
					if (!ReadFile(Handles.Read, Buffer.data(), static_cast<DWORD>(Buffer.size()), &Count, nullptr))
					{
						const auto Error = GetLastError();
						if (Error != ERROR_BROKEN_PIPE)
							ReadError = Error;
						break;
					}
					if (!Count)
						break;
					Output.append(Buffer.data(), Count);
				}
			}
			catch (...)
			{
				ReadException = std::current_exception();
			}
		});
	std::printf("RUNTIME_ITEM_EXTERNAL_CLIENT client_pid=%lu flags=CREATE_NO_WINDOW output=separate-pipe\n", Info.dwProcessId);
	const auto Start = GetTickCount64();
	bool TimedOut = false;
	if (Serve)
	{
		Serve();
		if (WaitForSingleObject(Handles.Process, 10000) != WAIT_OBJECT_0)
		{
			TimedOut = true;
			TerminateProcess(Handles.Process, 2);
		}
	}
	else
		while (WaitWithTestMessages(Handles.Process, 50) != WAIT_OBJECT_0)
			if (GetTickCount64() - Start > 10000)
			{
				TimedOut = true;
				TerminateProcess(Handles.Process, 2);
				break;
			}
	Reader.Worker.join();
	if (ReadException)
		std::rethrow_exception(ReadException);
	CHECK(ReadError == ERROR_SUCCESS);
	std::printf("RUNTIME_ITEM_EXTERNAL_OUTPUT_BEGIN client_pid=%lu bytes=%zu\n", Info.dwProcessId, Output.size());
	{
		std::string_view Remaining(Output);
		while (!Remaining.empty())
		{
			const auto End = Remaining.find('\n');
			const auto Line = Remaining.substr(0, End);
			std::printf("IDENTITY_CHILD %.*s\n", static_cast<int>(Line.size()), Line.data());
			if (End == std::string_view::npos)
				break;
			Remaining.remove_prefix(End + 1);
		}
	}
	std::printf("RUNTIME_ITEM_EXTERNAL_OUTPUT_END client_pid=%lu\n", Info.dwProcessId);
	if (TimedOut)
		throw std::runtime_error("External identity client timed out; owned child terminated.");
	DWORD Code = STILL_ACTIVE;
	CHECK(GetExitCodeProcess(Handles.Process, &Code) && Code == 0);
	return { std::move(Output), Code };
}

void AccessibilityExternalIdentity(HWND Window)
{
	const auto Child = AccessibilityExternalProcess(L"--accessibility-identity " + std::to_wstring(reinterpret_cast<std::uintptr_t>(Window)));
	const auto& Output = Child.Output;
	{
		CHECK(Output.find("ACCESSIBILITY_IDENTITY_PASS root=DCL item=DCL lookup=Name") != std::string::npos);
	}
	std::printf("ACCESSIBILITY_IDENTITY_CHILD_COMPLETE exit=%lu", Child.Exit);
	std::fputc(10, stdout);
}

void WriteAccessibleEdit(HWND Element)
{
	AccessibilityExternalProcess(L"--accessibility-write-edit " + std::to_wstring(reinterpret_cast<std::uintptr_t>(Element)));
	DrainAccessibleSourceCommands();
}

void CheckSearchClearButton(TApplication&, TForm&, TSearchBox&, TTextEdit&);

int AccessibilityEditChanges()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	int Changes = 0;
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& Search = Form->Create<TSearchBox>();
	auto& Text = Form->Create<TTextEdit>();
	auto& Numeric = Form->Create<TNumericUpDown>();
	auto& Mask = Form->Create<TMaskEdit>();
	auto& Combo = Form->Create<TComboBox>();
	auto& ComboEx = Form->Create<TComboBoxEx>();
	auto& Grid = Form->Create<TValueListEditor>();
	Combo.SetStyle(TComboBoxStyle::DropDown);
	ComboEx.SetStyle(TComboBoxStyle::DropDown);
	Grid.Strings = TStringList(std::array<std::wstring_view, 1>{ L"Number=10" });
	Grid.SetItemProp({ L"Number", {}, TValueEditStyle::PickList, TStringList(std::array<std::wstring_view, 2>{ L"10", L"42" }) });
	for (TWinControl* Control : std::array<TWinControl*, 7>{ &Search, &Text, &Numeric, &Mask, &Combo, &ComboEx, &Grid })
		Control->SetParent(Form.get());
	Form->Show(SW_SHOWNOACTIVATE);
	const auto SetText = [](auto& Control)
	{
		Control.SetText(L"45");
	};
	const auto CheckEdit = [&](auto& Control, HWND Element, HWND Editor, TEvent<>& Event, const auto& Set, int ModelEvents = 1)
	{
		Changes = 0;
		Event.BindRuntime(*Form,
			[&](TComponent&)
			{
				++Changes;
			});
		if (Element)
		{
			WriteAccessibleEdit(Element);
			CHECK(Changes == 1 && Control.GetEditText() == L"42");
		}
		const int Initial = Element ? 1 : 0;
		CHECK(SetWindowTextW(Editor, L"43"));
		CHECK(Changes == Initial + 1 && Control.GetEditText() == L"43");
		SendMessageW(Editor, EM_SETSEL, 2, 2);
		SendMessageW(Editor, WM_CHAR, L'4', 0);
		CHECK(Changes == Initial + 2 && Control.GetEditText() == L"434");
		Set(Control);
		Set(Control);
		CHECK(Changes == Initial + 2 + ModelEvents && Control.GetEditText() == L"45");
		Event.Clear();
	};
	const auto SearchEdit = GetDlgItem(Search.GetHandle(), 1);
	CheckEdit(Search, Search.GetHandle(), SearchEdit, Search.GetOnChange(), SetText);
	CheckEdit(Search, SearchEdit, SearchEdit, Search.GetOnChange(), SetText);
	CheckSearchClearButton(App, *Form, Search, Text);
	CheckEdit(Mask, Mask.GetHandle(), GetDlgItem(Mask.GetHandle(), 1), Mask.GetOnChange(), SetText);
	Mask.SetEditMask(L"00-00;0;_");
	Changes = 0;
	Mask.GetOnChange().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Changes;
		});
	WriteAccessibleEdit(Mask.GetHandle());
	CHECK(Changes == 1 && Mask.GetText() == L"42" && Mask.GetEditText() == L"42-__");
	Mask.GetOnChange().Clear();
	int ValueChanges = 0;
	Numeric.GetOnValueChanged().BindRuntime(*Form,
		[&](TComponent&)
		{
			++ValueChanges;
		});
	CheckEdit(
		Numeric, Numeric.GetHandle(), GetDlgItem(Numeric.GetHandle(), 1), Numeric.GetOnChange(),
		[](TNumericUpDown& C)
		{
			C.SetValue({ 45, 0 });
		},
		0);
	CHECK(ValueChanges == 2 && Numeric.GetValue().GetCoefficient() == 45);
	CheckEdit(Text, Text.GetHandle(), Text.GetHandle(), Text.GetOnEditChange(), SetText);
	Text.SetMultiline(true);
	// Multiline fields do not offer ValuePattern. Native writes still update their draft.
	CheckEdit(Text, nullptr, Text.GetHandle(), Text.GetOnEditChange(), SetText);
	COMBOBOXINFO Info{ sizeof(Info) };
	CHECK(GetComboBoxInfo(Combo.GetHandle(), &Info));
	CheckEdit(Combo, Combo.GetHandle(), Info.hwndItem, Combo.GetOnEditChange(), SetText, 0);
	const auto ImageEdit = reinterpret_cast<HWND>(SendMessageW(ComboEx.GetHandle(), CBEM_GETEDITCONTROL, 0, 0));
	CheckEdit(
		ComboEx, ImageEdit, ImageEdit, ComboEx.GetOnEditChange(),
		[](TComboBoxEx& C)
		{
			C.SetCaption(L"45");
		},
		0);
	Grid.SelectCell({ 1, 1 });
	CHECK(Grid.BeginEdit());
	auto& Pick = dynamic_cast<TTextEdit&>(Grid.GetControl(0));
	CHECK(Pick.GetHandle() == Grid.GetEditorHandle());
	CheckEdit(Pick, Pick.GetHandle(), Pick.GetHandle(), Pick.GetOnEditChange(), SetText);
	CHECK(Grid.EndEdit(true) && Grid.GetStrings().GetItem(0) == L"Number=45");
	return 0;
}

void CheckVirtualReportFocus(TListView&);

LRESULT CALLBACK ChangeReportCount(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
{
	if (Message == WM_APP + 0x197)
	{
		auto& List = *reinterpret_cast<TListView*>(Data);
		const int Count = static_cast<int>(W);
		if (Count < List.GetItemCount())
			CHECK(GetFocus() == Window && ListView_GetNextItem(Window, -1, LVNI_FOCUSED) == List.GetItemCount() - 1);
		List.SetItemCount(Count);
		return 0;
	}
	return DefSubclassProc(Window, Message, W, L);
}

void CheckRemoteItemEvents()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	Form->SetGeometry(TFormGeometry{ { 40, 40 }, { 360, 240 } });
	auto& Other = Form->Create<TButton>();
	Other.Parent = Form.get();
	RealizeHost(*Form, TDesktopPolicy::VisibleNoActivate);
	SetActiveWindow(Form->GetHandle());
	const auto Client = [&](TWinControl& Control)
	{
		CHECK(AccessibilityExternalProcess(L"--accessibility-item-input " + std::to_wstring(reinterpret_cast<uintptr_t>(Control.GetHandle()))).Exit ==
			0);
		DrainAccessibleSourceCommands();
	};
	const auto Prepare = [&](TWinControl& Control)
	{
		Control.Parent = Form.get();
		Control.Realize();
		Detail::TFormAccess::Focus(Other, Other.GetHandle());
	};
	const auto Select = [&](TWinControl& Control, TEvent<>& Event)
	{
		unsigned Changes = 0;
		Event.BindRuntime(*Form,
			[&](TComponent&)
			{
				++Changes;
			});
		Client(Control);
		CHECK(Changes == 1);
		Event.Clear();
		Form->Erase(Control);
	};
	const std::array<std::wstring_view, 2> Labels{ L"First choice", L"Second choice" };
	auto& Bar = Form->Create<TToolBar>();
	Bar.SetShowCaptions(true);
	Bar.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(Labels[0]);
	auto& Command = Bar.AddItem(TToolBarButtonStyle::Push);
	Command.SetLocalCaption(Labels[1]);
	Prepare(Bar);
	Client(Bar);
	CHECK(GetFocus() == Other.GetHandle());
	Bar.SetTabStop(true);
	unsigned Clicks = 0;
	Command.GetOnClick().BindRuntime(*Form,
		[&](TComponent&)
		{
			++Clicks;
			CHECK(GetFocus() == Bar.GetHandle());
			Bar.Erase(Command);
			auto Dialog = MakeComponent<TForm>(TConstructionContext(Ui));
			Detail::TFormTestAccess::BeforeModalLoop(
				[](TForm& Modal)
				{
					PostMessageW(Modal.GetHandle(), WM_CLOSE, 0, 0);
				});
			Dialog->ShowModal(*Form);
		});
	auto SecondForm = MakeComponent<TForm>(TConstructionContext(Ui));
	SecondForm->Show();
	SetActiveWindow(SecondForm->GetHandle());
	CHECK(GetActiveWindow() == SecondForm->GetHandle());
	{
		auto Raw = NativeAccessibleRaw(Bar);
		Microsoft::WRL::ComPtr<IRawElementProviderFragment> Toolbar, First;
		CHECK(Raw.As(&Toolbar) == S_OK && Toolbar->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
		const auto Modal = Detail::TFormAccess::BeginNativeDialog(*Form);
		CHECK(First->SetFocus() == UIA_E_INVALIDOPERATION);
		Detail::TFormAccess::EndNativeDialog(Modal);
		Form->SetEnabled(false);
		CHECK(First->SetFocus() == UIA_E_INVALIDOPERATION);
		Form->SetEnabled(true);
		CHECK(GetActiveWindow() == SecondForm->GetHandle());
		CHECK(First->SetFocus() == S_OK && GetActiveWindow() == SecondForm->GetHandle());
		DrainAccessibleSourceCommands();
		CHECK(GetActiveWindow() == Form->GetHandle() && GetFocus() == Bar.GetHandle() && SendMessageW(Bar.GetHandle(), TB_GETHOTITEM, 0, 0) == 0);
	}
	SetActiveWindow(SecondForm->GetHandle());
	Client(Bar);
	CHECK(Clicks == 1 && GetActiveWindow() == Form->GetHandle());
	Form->Erase(Bar);
	auto& List = Form->Create<TListBox>();
	List.SetItems(Labels, 0);
	Prepare(List);
	Select(List, List.GetOnSelectionChange());
	auto& CheckList = Form->Create<TCheckListBox>();
	CheckList.SetItems(Labels, 0);
	Prepare(CheckList);
	Select(CheckList, CheckList.GetOnSelectionChange());
	auto& Stored = Form->Create<TListView>();
	Stored.SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Item", 100 } }));
	Stored.SetItems(TListItemCollection(std::array{ TListViewItem{ "one", L"First choice" }, TListViewItem{ "two", L"Second choice" } }));
	Prepare(Stored);
	Select(Stored, Stored.GetOnSelectionChange());
	auto& Tree = Form->Create<TTreeView>();
	Tree.AddNode({}, Labels[0]);
	Tree.AddNode({}, Labels[1]);
	Prepare(Tree);
	Select(Tree, Tree.GetOnSelectionChange());
	auto& Tabs = Form->Create<TTabControl>();
	Tabs.SetTabs(TStringList(Labels));
	Prepare(Tabs);
	Select(Tabs, Tabs.GetOnChange());
	auto& Pages = Form->Create<TPageControl>();
	Pages.AddPage(Labels[0]);
	Pages.AddPage(Labels[1]);
	Prepare(Pages);
	Select(Pages, Pages.GetOnPageChange());
	auto& Properties = Form->Create<TPropertyGrid>();
	Properties.SetPropertySort(TPropertySort::Unsorted);
	TPropertyGridRow First, Second;
	First.Key = "first";
	First.Name = Labels[0];
	Second.Key = "second";
	Second.Name = Labels[1];
	Properties.SetRows(std::array{ First, Second });
	Prepare(Properties);
	Select(Properties, Properties.GetOnSelectionChange());
	auto& Combo = Form->Create<TComboBox>();
	Combo.SetItems(Labels, 0);
	Prepare(Combo);
	Combo.SetDroppedDown(true);
	Select(Combo, Combo.GetOnSelectionChange());
	CHECK(!App.GetLastException());
}

void AccessibilityOwnerDataText()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	Form->SetGeometry(TFormGeometry{ { 100, 100 }, { 340, 200 } });
	auto& Panel = Form->Create<TPanel>();
	Panel.Parent = Form.get();
	Panel.SetAlign(TAlign::Client);
	Panel.AccessibleView = TAccessibleViewMembership::Raw;
	auto& List = Form->Create<TListView>();
	List.SetParent(&Panel);
	List.SetAlign(TAlign::Client);
	List.SetHeaderTabStop(true);
	List.AccessibleView = TAccessibleViewMembership::Control;
	List.SetOwnerData(true);
	List.SetAccessibleName(TExplicitAccessibleText{ L"Details" });
	List.SetAccessibleDescription(TExplicitAccessibleText{ L"Processes" });
	List.SetHint(L"Select a row|Process details");
	RealizeHost(*Form, TDesktopPolicy::Hidden);
	const auto CheckText = [&](const char* Name)
	{
		const auto Child =
			AccessibilityExternalProcess(L"--accessibility-proxy-text " + std::to_wstring(reinterpret_cast<std::uintptr_t>(List.GetHandle())));
		const auto Has = [&](PROPERTYID Id, const char* Text)
		{
			return Child.Output.find("UIA " + std::to_string(Id) + "=[" + Text + "]") != std::string::npos;
		};
		CHECK(Has(UIA_FrameworkIdPropertyId, List.GetOwnerData() && List.GetStyle() == TListViewStyle::Icon ? "Win32" : "DCL"));
		const auto View = List.GetAccessibleView();
		const auto Views = View == TAccessibleViewMembership::Raw ? "0,0" : View == TAccessibleViewMembership::Control ? "1,0" : "1,1";
		CHECK(Child.Output.find(std::string("Views=") + Views) != std::string::npos);
		if (View != TAccessibleViewMembership::Raw)
		{
			const auto Parent = std::to_string(reinterpret_cast<std::uintptr_t>(Form->GetHandle()));
			CHECK(Child.Output.find("ControlParent=" + Parent) != std::string::npos);
		}
		CHECK(Has(UIA_NamePropertyId, Name));
		CHECK(Has(UIA_FullDescriptionPropertyId, "Processes"));
		CHECK(Has(UIA_HelpTextPropertyId, "Select a row"));
		CHECK(Child.Output.find(std::string("MSAA Name=[") + Name + "]") != std::string::npos);
	};
	CheckText("Details");
	std::vector<TListViewColumn> Columns;
	for (int I = 0; I < 10; ++I)
		Columns.push_back({ L"Field " + std::to_wstring(I), 80 });
	List.SetColumns(TListColumnCollection(Columns));
	List.SetItemCount(2000);
	std::vector<std::pair<int, int>> Reads;
	List.GetOnData().BindRuntime(*Form,
		[&](TComponent&, TListDataArgs& A)
		{
			Reads.emplace_back(A.Row, A.Column);
			if (!A.Text.empty())
				swprintf_s(A.Text.data(), A.Text.size(), L"%d/%d", A.Row, A.Column);
		});
	RealizeHost(*Form, TDesktopPolicy::VisibleNoActivate);
	int Column = -1, Activated = -1;
	unsigned SelectedLast = 0;
	List.GetOnRowSelectionChange().BindRuntime(*Form,
		[&](TComponent&, int First, int Last, bool Selected)
		{
			if (Selected && First == 1999 && Last == 1999)
				++SelectedLast;
		});
	List.SetSelectedRows(std::array{ 1999 });
	List.SetSelectedRows({});
	CHECK(SelectedLast == 0);
	List.GetOnColumnClick().BindRuntime(*Form,
		[&](TComponent&, int Index)
		{
			Column = Index;
		});
	List.GetOnActivate().BindRuntime(*Form,
		[&](TComponent&)
		{
			Activated = List.GetActivatedRow();
		});
	SetActiveWindow(Form->GetHandle());
	Detail::TFormAccess::Focus(*Form, Form->GetHandle());
	CHECK(SetWindowSubclass(List.GetHandle(), ChangeReportCount, 1, reinterpret_cast<DWORD_PTR>(&List)));
	auto OtherWindow = MakeComponent<TForm>(TConstructionContext(Ui));
	OtherWindow->Show();
	SetActiveWindow(OtherWindow->GetHandle());
	CHECK(GetActiveWindow() == OtherWindow->GetHandle());
	const auto Walk =
		AccessibilityExternalProcess(L"--accessibility-virtual-report " + std::to_wstring(reinterpret_cast<uintptr_t>(List.GetHandle())));
	CHECK(RemoveWindowSubclass(List.GetHandle(), ChangeReportCount, 1));
	CHECK(Walk.Exit == 0);
	CHECK(Column == 9 && Activated == 1999 && SelectedLast == 1);
	CHECK(ListView_GetTopIndex(List.GetHandle()) > 0);
	List.RecreateHandle();
	{
		auto Raw = NativeAccessibleRaw(List);
		auto Grid = NativeAccessiblePattern<IGridProvider>(*Raw.Get(), UIA_GridPatternId);
		Microsoft::WRL::ComPtr<IRawElementProviderSimple> Cell;
		CHECK(Grid->GetItem(51, 2, &Cell) == S_OK && Cell);
		List.SetFocusedRow(-1);
		List.SetSelectedRows({});
		Reads.clear();
		TAccessiblePublicationTrace Trace(List.GetHandle());
		List.UpdateAll();
		CHECK(std::ranges::find(Reads, std::pair{ 51, 2 }) != Reads.end());
		using V = Detail::TListViewAccessibilityAccess;
		const auto RowId = V::VirtualPart(List, 51), CellId = V::VirtualPart(List, 51, 2);
		bool PublishedCell = false;
		for (const auto& O : Trace.Entries())
		{
			if (std::string_view(O.Event) != "source-read" || !O.Part || O.Part == V::Header(List))
				continue;
			const auto Kind = V::Part(List, O.Part).Kind;
			if (Kind == Detail::TListAccessiblePartKind::Cell || Kind == Detail::TListAccessiblePartKind::Item)
			{
				PublishedCell |= O.Part == CellId;
				CHECK(O.Part == RowId || O.Part == CellId);
			}
		}
		CHECK(PublishedCell);
		List.SetSelectedRows(std::array{ 51 });
		auto Selection = NativeAccessiblePattern<ISelectionProvider>(*Raw.Get(), UIA_SelectionPatternId);
		SAFEARRAY* Selected = nullptr;
		LONG Last = -1;
		CHECK(Selection->GetSelection(&Selected) == S_OK && Selected);
		if (Selected)
		{
			CHECK(SafeArrayGetUBound(Selected, 1, &Last) == S_OK && Last == 0);
			SafeArrayDestroy(Selected);
		}
	}
	CheckVirtualReportFocus(List);
	List.SetAccessibleName(TExplicitAccessibleText{ L"Services" });
	CheckText("Services");
	List.AccessibleView = TAccessibleViewMembership::Raw;
	List.RecreateHandle();
	CheckText("Services");
	List.SetOwnerData(false);
	CheckText("Services");
	List.AccessibleView = TAccessibleViewMembership::Content;
	List.SetOwnerData(true);
	CheckText("Services");
	List.SetStyle(TListViewStyle::Icon);
	CheckText("Services");
	List.SetAccessibleName(TAutomaticAccessibleText{});
	CheckText("");
	auto& Report = Form->Create<AccessibleReportTest::TReportControl>();
	Report.SetParent(Form.get());
	Detail::TFormAccess::Focus(Report, Report.GetHandle());
	const auto Custom =
		AccessibilityExternalProcess(L"--accessibility-custom-report " + std::to_wstring(reinterpret_cast<uintptr_t>(Report.GetHandle())));
	CHECK(Custom.Exit == 0 && Report.ScrollCalls == 5 && Report.LastPart == Report.Grid &&
		Report.LastOperation == TAccessibleOperation::FocusInternal && GetFocus() == Report.GetHandle());
	CHECK(!App.GetLastException());
}

void AccessibilityFreshProcessIdentity()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& List = Root->Create<TListBox>();
	List.Parent = Root.get();
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 150, 50 });
	List.SetItems(std::array<std::wstring_view, 1>{ L"runtime item" }, 0);
	RealizeHost(*Root, TDesktopPolicy::Hidden);
	AccessibilityExternalIdentity(List.GetHandle());
	CHECK(!App.GetLastException());
}
enum class TAccessibilityRetirementKind
{
	Window,
	Component,
	Form
};

// The external UIA client can exit before COM delivers its final releases to this apartment.
std::array<unsigned, 2> AccessibilitySettledResidue()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	const auto Deadline = GetTickCount64() + 10000;
	for (;;)
	{
		MSG Message{};
		while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&Message);
			DispatchMessageW(&Message);
		}
		A::Drain();
		const auto Residue = A::ProviderResidue();
		const auto Now = GetTickCount64();
		if ((!Residue[0] && !Residue[1]) || Now >= Deadline)
			return Residue;
		// Releases on a COM worker need not post a message to the apartment.
		MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(std::min<ULONGLONG>(50, Deadline - Now)), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
	}
}

void AccessibilityListWindowRetirement(TAccessibilityRetirementKind Kind = TAccessibilityRetirementKind::Window)
{
	using A = Detail::TNativeAccessibilityTestAccess;
	const auto Before = AccessibilitySettledResidue();
	TAccessibleDisconnectionGuard Teardown;
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		auto& List = Root->Create<TListBox>();
		List.Parent = Root.get();
		List.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 40 });
		const std::array<std::wstring_view, 8> Rows{ L"event 0", L"event 1", L"event 2", L"event 3", L"event 4", L"event 5", L"event 6", L"event 7" };
		List.SetItems(Rows, 0);
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		std::unique_ptr<TAccessibilityEventClient> FormListener;
		Microsoft::WRL::ComPtr<IRawElementProviderSimple> FormProvider;
		if (Kind == TAccessibilityRetirementKind::Form)
		{
			FormProvider = NativeAccessibleRaw(*Root);
			FormListener = std::make_unique<TAccessibilityEventClient>(Root->GetHandle());
			CHECK(FormListener->Code == S_OK);
		}
		TAccessibilityEventClient Listening(List.GetHandle());
		CHECK(Listening.Code == S_OK);
		Listening.Selection();
		CHECK(Listening.Code == S_OK);
		List.SetSelectedIndex(1);
		Listening.Wait(
			[](const auto& Events)
			{
				return std::any_of(Events.begin(), Events.end(),
					[](const auto& E)
					{
						return E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_SelectionItem_ElementSelectedEventId;
					});
			});
		List.SetItems({});
		Listening.Wait(
			[](const auto& Events)
			{
				return std::any_of(Events.begin(), Events.end(),
					[](const auto& E)
					{
						return E.Kind == TAccessibleClientEvent::TKind::Structure && E.Id == StructureChangeType_ChildrenInvalidated;
					});
			});
		List.SetItems({});
		Listening.Selection();
		CHECK(Listening.Code == S_OK && Listening.SelectedIds.empty());
		const std::array<std::wstring_view, 3> Replacement{ L"alpha", L"beta", L"gamma" };
		const std::array Patch{ TPropertyAssignment{ "Items", TStringList(Replacement) }, TPropertyAssignment{ "SelectedIndices", TIndexSet{ 1 } } };
		auto Write = TListBox::StaticClass().PrepareEdit(List, Patch);
		Write.Apply();
		Listening.Selection();
		CHECK(Listening.Code == S_OK && Listening.SelectedNames == std::vector<std::wstring>{ L"beta" });
		std::unique_ptr<TAccessibilityDiagnosticClient> Held;
		{
			Held = std::make_unique<TAccessibilityDiagnosticClient>(List.GetHandle());
			Held->Phase(1);
			CHECK(Held->Code == S_OK && Held->Framework == L"DCL");
			Held->Input = L"beta";
			Held->Phase(14);
			CHECK(Held->Code == S_OK && Listening.SelectedIds == std::vector<std::vector<int>>{ Held->ItemRuntime });
			Held->Phase(10);
			std::printf("ACCESSIBILITY_WINDOW_RETIREMENT boundary=before hr=%08lx name=[%ls] runtime=", static_cast<unsigned long>(Held->Code),
				Held->Name.c_str());
			for (const auto N : Held->ItemRuntime)
				std::printf("%d,", N);
			std::puts("");
			CHECK(Held->Code == S_OK && Held->Name == L"beta");
		}
		if (Kind == TAccessibilityRetirementKind::Window)
			Root->ReleaseHandle();
		else if (Kind == TAccessibilityRetirementKind::Component)
			Root->Erase(List);
		else
			Root.reset();
		A::Drain();
		if (FormProvider)
		{
			VARIANT Value{};
			CHECK(FormProvider->GetPropertyValue(UIA_NamePropertyId, &Value) == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
			VariantClear(&Value);
			FormProvider.Reset();
			FormListener->Close();
		}
		if (Held)
		{
			Held->Phase(10);
			std::printf("ACCESSIBILITY_WINDOW_RETIREMENT boundary=after hr=%08lx retained_name=[%ls] runtime=",
				static_cast<unsigned long>(Held->Code), Held->Name.c_str());
			for (const auto N : Held->ItemRuntime)
				std::printf("%d,", N);
			std::puts("");
			std::printf("ACCESSIBILITY_WINDOW_RETIREMENT held_item_hr=%08lx expected=%08lx\n", static_cast<unsigned long>(Held->Code),
				static_cast<unsigned long>(UIA_E_ELEMENTNOTAVAILABLE));
			CHECK(Held->Code == UIA_E_ELEMENTNOTAVAILABLE);
		}
		Held.reset();
		Listening.Close();
		CHECK(!App.GetLastException());
	}
	const auto After = AccessibilitySettledResidue();
	std::printf("ACCESSIBILITY_WINDOW_RETIREMENT providers=%u before=%u queued=%u before_queued=%u\n", After[0], Before[0], After[1], Before[1]);
	CHECK(Before[0] == 0 && Before[1] == 0 && After == Before);
}

void AccessibilityRuntimeItemShell()
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	const auto Before = Detail::TStartupTestAccess::Observe();
	ComPtr<IRawElementProviderSimple> Held, ItemRaw;
	ComPtr<IRawElementProviderFragment> RootTree, Item;
	ComPtr<IRawElementProviderFragmentRoot> CapturedRoot;
	std::vector<LONG> Runtime;
	std::unique_ptr<TAccessibilityDiagnosticClient> Client;
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		Root->SetGeometry(TFormGeometry{ { 100, 100 }, { 240, 160 } });
		auto& List = Root->Create<TListBox>();
		List.Parent = Root.get();
		List.SetGeometry(TChildGeometry{ { 0, 0 }, 150, 50 });
		const std::array<std::wstring_view, 1> Labels{ L"runtime item" };
		List.SetItems(Labels, 0);
		RealizeHost(*Root, TDesktopPolicy::Hidden);
		Held = NativeAccessibleRaw(List);
		CHECK(Held.As(&RootTree) == S_OK && RootTree);
		if (!RootTree)
			throw std::runtime_error("Runtime root fragment missing.");
		CHECK(RootTree->Navigate(NavigateDirection_FirstChild, &Item) == S_OK && Item);
		if (!Item)
			throw std::runtime_error("Runtime item fragment missing.");
		CHECK(Item.As(&ItemRaw) == S_OK && ItemRaw);
		if (!ItemRaw)
			throw std::runtime_error("Runtime item provider missing.");
		CHECK(Item->get_FragmentRoot(&CapturedRoot) == S_OK && CapturedRoot);
		if (!CapturedRoot)
			throw std::runtime_error("Runtime fragment root missing.");
		Runtime = AccessibleItemRuntime(*Item.Get());
		Client = std::make_unique<TAccessibilityDiagnosticClient>(List.GetHandle());
		Client->Phase(1);
		Client->Phase(9);
		std::printf("ACCESSIBILITY_RUNTIME_ITEM_CLIENT phase=initial-item hr=%08lx name=[%ls]\n", static_cast<unsigned long>(Client->Code),
			Client->Name.c_str());
		CHECK(Client->Code == S_OK && Client->Name == L"runtime item");
		CHECK(!App.GetLastException());
	}
	A::Drain();
	const auto After = Detail::TStartupTestAccess::Observe();
	CHECK(After.ClassLeases == Before.ClassLeases);
	Client->Phase(10);
	std::printf("ACCESSIBILITY_RUNTIME_ITEM_CLIENT phase=retired-item hr=%08lx expected=%08lx retained_name=[%ls]\n",
		static_cast<unsigned long>(Client->Code), static_cast<unsigned long>(UIA_E_ELEMENTNOTAVAILABLE), Client->Name.c_str());
	CHECK(Client->Code == UIA_E_ELEMENTNOTAVAILABLE);
	Client.reset();
	VARIANT Value{};
	const auto RawName = ItemRaw->GetPropertyValue(UIA_NamePropertyId, &Value);
	std::printf("ACCESSIBILITY_RUNTIME_ITEM_RAW phase=retired-item hr=%08lx expected=%08lx type=%u\n", static_cast<unsigned long>(RawName),
		static_cast<unsigned long>(UIA_E_ELEMENTNOTAVAILABLE), static_cast<unsigned>(Value.vt));
	CHECK(RawName == UIA_E_ELEMENTNOTAVAILABLE && Value.vt == VT_EMPTY);
	CHECK(ItemRaw->GetPropertyValue(UIA_NativeWindowHandlePropertyId, &Value) == S_OK && Value.vt == VT_I4 && Value.lVal == 0);
	VariantClear(&Value);
	CHECK(AccessibleItemRuntime(*Item.Get()) == Runtime && Item->SetFocus() == UIA_E_ELEMENTNOTAVAILABLE);
	ComPtr<IRawElementProviderFragment> Parent;
	ComPtr<IRawElementProviderFragmentRoot> ItemRoot;
	CHECK(Item->Navigate(NavigateDirection_Parent, &Parent) == S_OK && Parent.Get() == RootTree.Get());
	CHECK(Item->get_FragmentRoot(&ItemRoot) == S_OK && ItemRoot.Get() == CapturedRoot.Get());
	ComPtr<IRawElementProviderSimple> Host;
	CHECK(ItemRaw->get_HostRawElementProvider(&Host) == S_OK && !Host);
	CHECK(Held->get_HostRawElementProvider(&Host) == UIA_E_ELEMENTNOTAVAILABLE && !Host);
	CHECK(Detail::TStartupTestAccess::Observe().ClassLeases == Before.ClassLeases);
	std::puts(
		"ACCESSIBILITY_RUNTIME_ITEM context_gone=1 application_gone=1 class_leases_balanced=1 ole_balanced=1 real_client_retired=1 immutable_runtime=1 captured_root=1 routing_identity=1 host_null=1 destroyed_root_unavailable=1");
}
