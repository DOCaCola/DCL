// A source controlled by the test. Text and files use global memory, the
// application format uses a stream and the source requests completion.
struct TTestDropData final
	: IDataObject
	, IDataObjectAsyncCapability
{
	ULONG References = 1;
	int Starts = 0, Ends = 0;
	DWORD Result = 0;
	HRESULT Status = E_FAIL;
	UINT Format = RegisterClipboardFormatW(L"DCL.Drag.Stream");

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID I, void** Out) override
	{
		*Out = nullptr;
		if (I == IID_IUnknown || I == IID_IDataObject)
			*Out = static_cast<IDataObject*>(this);
		else if (I == __uuidof(IDataObjectAsyncCapability))
			*Out = static_cast<IDataObjectAsyncCapability*>(this);
		else
			return E_NOINTERFACE;
		AddRef();
		return S_OK;
	}

	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return ++References;
	}

	ULONG STDMETHODCALLTYPE Release() override
	{
		return --References;
	}

	HRESULT STDMETHODCALLTYPE SetAsyncMode(BOOL) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE GetAsyncMode(BOOL* Value) override
	{
		*Value = TRUE;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE StartOperation(IBindCtx*) override
	{
		++Starts;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE InOperation(BOOL* Value) override
	{
		*Value = Starts != Ends;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE EndOperation(HRESULT H, IBindCtx*, DWORD E) override
	{
		Status = H;
		Result = E;
		++Ends;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* F) override
	{
		if (F->cfFormat == Format)
			return F->tymed & TYMED_ISTREAM ? S_OK : DV_E_TYMED;
		return F->cfFormat == CF_HDROP || F->cfFormat == CF_UNICODETEXT ? S_OK : DV_E_FORMATETC;
	}

	HRESULT STDMETHODCALLTYPE GetData(FORMATETC* F, STGMEDIUM* M) override
	{
		*M = {};
		if (F->cfFormat == Format)
		{
			M->tymed = TYMED_ISTREAM;
			const auto H = CreateStreamOnHGlobal(nullptr, TRUE, &M->pstm);
			if (FAILED(H))
				return H;
			return M->pstm->Write("abc", 3, nullptr);
		}
		const wchar_t Text[] = L"Drag text";
		const wchar_t Names[] = L"C:\\One.txt\0D:\\Two.txt\0";
		const bool Files = F->cfFormat == CF_HDROP;
		M->tymed = TYMED_HGLOBAL;
		M->hGlobal = GlobalAlloc(GHND, Files ? sizeof(DROPFILES) + sizeof(Names) : sizeof(Text));
		auto* P = GlobalLock(M->hGlobal);
		if (Files)
		{
			auto* Header = static_cast<DROPFILES*>(P);
			Header->pFiles = sizeof(DROPFILES);
			Header->fWide = TRUE;
			std::memcpy(Header + 1, Names, sizeof Names);
		}
		else
			std::memcpy(P, Text, sizeof Text);
		GlobalUnlock(M->hGlobal);
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*, STGMEDIUM*) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*, FORMATETC*) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SetData(FORMATETC*, STGMEDIUM*, BOOL) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD, IEnumFORMATETC**) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override
	{
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override
	{
		return E_NOTIMPL;
	}
};

void ExternalDrops()
{
	TTestDropData Data;
	TFixture F;
	auto& Panel = F.Add<TPanel>();
	auto& Shape = F.Form->Create<TShape>();
	Shape.Parent = &Panel;
	Shape.SetGeometry(TChildGeometry{ { 0, 0 }, 60, 50 });
	Shape.AllowDrop = true;
	F.Form->Show(SW_SHOWNORMAL);
	F.App.ProcessMessages();
	using Microsoft::WRL::ComPtr;
	ComPtr<IDropTarget> O = Detail::RegisteredDropTarget(Panel);
	CHECK(O && !Panel.AllowDrop);
	const auto At = [](TWinControl& Host, int X, int Y)
	{
		POINT P{ X, Y };
		ClientToScreen(Host.GetHandle(), &P);
		return POINTL{ P.x, P.y };
	};
	std::string Calls;
	bool Good = true;
	Shape.GetOnDragEnter().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& A)
		{
			Calls += 'e';
			Good &= !A.Source && A.ClientPosition.X == 8 && A.Effect == TDragEffect::None && A.Data.ContainsText() && A.Data.ContainsFiles();
			A.Effect = TDragEffect::Copy;
		});
	Shape.GetOnDragOver().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& A)
		{
			Calls += 'o';
			Good &= A.Effect == TDragEffect::Copy && A.Data.GetText() == L"Drag text";
		});
	Shape.GetOnDragLeave().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs&)
		{
			Calls += 'l';
		});
	Panel.GetOnDragEnter().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& A)
		{
			Calls += 'E';
			A.Effect = TDragEffect::Copy;
		});
	Panel.GetOnDragLeave().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs&)
		{
			Calls += 'L';
		});
	Panel.GetOnDragOver().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& A)
		{
			Calls += 'O';
			Good &= A.Effect == TDragEffect::Copy;
		});
	Panel.GetOnDragDrop().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& A)
		{
			Calls += 'D';
			Good &= A.Effect == TDragEffect::Copy && !A.Source && Data.Starts == 1 && !Data.Ends;
			const auto Bytes = A.Data.GetData(Data.Format);
			Good &= Bytes && Bytes->size() == 3 && std::memcmp(Bytes->data(), "abc", 3) == 0 && !A.Data.GetData(CF_WAVE);
			Good &= A.Data.GetFiles() == std::vector<std::wstring>{ L"C:\\One.txt", L"D:\\Two.txt" };
		});
	const auto A = At(Panel, 8, 9), B = At(Panel, 160, 20);
	DWORD E = DROPEFFECT_COPY;
	CHECK(O->DragEnter(&Data, MK_LBUTTON, A, &E) == S_OK && E == DROPEFFECT_COPY);
	CHECK(O->DragOver(0, A, &E) == S_OK && E == DROPEFFECT_COPY);
	Panel.AllowDrop = true;
	CHECK(O->DragOver(0, B, &E) == S_OK && E == DROPEFFECT_COPY);
	CHECK(O->Drop(&Data, 0, B, &E) == S_OK && E == DROPEFFECT_COPY);
	CHECK(Calls == "eolEOD" && Good && Data.Ends == 1 && Data.Status == S_OK && Data.Result == DROPEFFECT_COPY && Data.References == 1);
	Calls.clear();
	const auto Enter = [&]
	{
		E = DROPEFFECT_COPY;
		CHECK(O->DragEnter(&Data, 0, A, &E) == S_OK && E == DROPEFFECT_COPY);
	};
	Enter();
	Shape.Enabled = false;
	CHECK(Calls == "el");
	CHECK(O->DragOver(0, A, &E) == S_OK && E == DROPEFFECT_COPY);
	CHECK(O->DragLeave() == S_OK && Calls == "elEOL");
	Calls.clear();
	Shape.Enabled = true;
	Enter();
	Shape.Visible = false;
	Shape.Visible = true;
	Enter();
	Shape.AllowDrop = false;
	Shape.AllowDrop = true;
	Enter();
	F.Form->Erase(Shape);
	CHECK(Calls == "elelel");
	Calls.clear();
	Enter();
	Panel.RecreateHandle();
	CHECK(Calls == "EL" && Detail::RegisteredDropTarget(Panel));
	CHECK(O->DragOver(0, B, &E) == S_OK && E == 0);
	O = Detail::RegisteredDropTarget(Panel);
	Enter();
	Panel.AllowDrop = false;
	CHECK(Calls == "ELEL" && !Detail::RegisteredDropTarget(Panel) && Data.References == 1 && Good);
	Panel.AllowDrop = true;
	auto& Rich = F.Form->Create<TRichEdit>();
	Rich.Parent = &Panel;
	Rich.SetGeometry(TChildGeometry{ { 0, 0 }, 125, 80 });
	F.App.ProcessMessages();
	const auto NativeTarget = [&]
	{
		return GetPropW(Rich.GetHandle(), L"OleDropTargetInterface") != nullptr;
	};
	CHECK(NativeTarget() && !Detail::RegisteredDropTarget(Rich));
	Rich.SetLines(TStringList(std::array<std::wstring_view, 1>{ L"Keep the formatting" }));
	Rich.SetSelection({ 5, 8 });
	CHARFORMAT2W Bold{ sizeof(Bold) };
	Bold.dwMask = CFM_BOLD;
	Bold.dwEffects = CFE_BOLD;
	Rich.SetSelAttributes(Bold);
	const auto Check = [&](bool Active, bool Modified)
	{
		CHECK(NativeTarget() && Rich.AllowDrop == Active && !!Detail::RegisteredDropTarget(Rich) == Active);
		CHECK(Rich.GetLines().GetItem(0) == L"Keep the formatting");
		const auto Selection = Rich.GetSelection();
		CHECK(Selection.Start == 5 && Selection.End == 8 && (Rich.GetSelAttributes().dwEffects & CFE_BOLD));
		CHECK(!!NativeSendMessage(Rich.GetHandle(), EM_GETMODIFY, 0, 0) == Modified);
	};
	for (bool Active : { true, false, true })
	{
		NativeSendMessage(Rich.GetHandle(), EM_SETMODIFY, Active, 0);
		Rich.AllowDrop = Active;
		Check(Active, Active);
	}
	Rich.RecreateHandle();
	CHECK(Detail::RegisteredDropTarget(Rich));
	for (bool Active : { false, true, false })
	{
		NativeSendMessage(Rich.GetHandle(), EM_SETMODIFY, !Active, 0);
		auto Write = TRichEdit::StaticClass().PrepareEdit(Rich, std::array{ TPropertyAssignment{ "AllowDrop", Active } });
		Write.Apply();
		Check(Active, !Active);
	}
	Calls.clear();
	O = Detail::RegisteredDropTarget(Panel);
	E = DROPEFFECT_COPY;
	CHECK(O->DragEnter(&Data, 0, A, &E) == S_OK && E == 0 && Calls.empty());
	O->DragLeave();
}

void DropFailures()
{
	for (int Stage : { 0, 1, 2 })
	{
		TUiContext Ui;
		TApplication App(Ui);
		App.StopOnException = false;
		auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
		Form->Visible = true;
		Form->AllowDrop = true;
		auto& Events = Form->Create<TApplicationEvents>();
		TTestDropData Data;
		int Reports = 0, Attempts = 0, Leaves = 0;
		const auto Fail = [&](int At)
		{
			if (Stage == At)
			{
				++Attempts;
				throw std::runtime_error("Drop callback");
			}
		};
		Form->GetOnDragEnter().BindRuntime(*Form,
			[&](TComponent&, TDragArgs& A)
			{
				A.Effect = TDragEffect::Copy;
				Fail(0);
			});
		Form->GetOnDragOver().BindRuntime(*Form,
			[&](TComponent&, TDragArgs&)
			{
				Fail(1);
			});
		Form->GetOnDragDrop().BindRuntime(*Form,
			[&](TComponent&, TDragArgs&)
			{
				Fail(2);
			});
		Form->GetOnDragLeave().BindRuntime(*Form,
			[&](TComponent&, TDragArgs&)
			{
				++Leaves;
			});
		Events.GetOnException().BindRuntime(Events,
			[&](TComponent&, const std::exception_ptr& Error)
			{
				try
				{
					std::rethrow_exception(Error);
				}
				catch (const std::runtime_error& E)
				{
					if (std::string_view(E.what()) == "Drop callback")
						++Reports;
				}
			});
		CHECK(Ui.GetDispatcher().Queue(
			[&]
			{
				auto* O = Detail::RegisteredDropTarget(*Form);
				POINT P{ 10, 10 };
				ClientToScreen(Form->GetHandle(), &P);
				const POINTL Pt{ P.x, P.y };
				DWORD E = DROPEFFECT_COPY;
				CHECK(O && O->DragEnter(&Data, 0, Pt, &E) == S_OK);
				for (int I = 0; I < 3; ++I)
				{
					E = DROPEFFECT_COPY;
					CHECK(O->DragOver(0, Pt, &E) == S_OK && E == static_cast<DWORD>(Stage == 2 ? DROPEFFECT_COPY : DROPEFFECT_NONE));
				}
				E = DROPEFFECT_COPY;
				CHECK(O->Drop(&Data, 0, Pt, &E) == S_OK && E == 0);
				App.Terminate();
			}));
		CHECK(App.Run(*Form) == 0 && !App.GetLastException());
		CHECK(Attempts == 1 && Reports == 1 && Leaves == (Stage == 2 ? 0 : 1));
		CHECK(Data.References == 1 && Data.Starts == Data.Ends && (Stage != 2 || (Data.Ends == 1 && FAILED(Data.Status) && Data.Result == 0)));
	}
}

struct TDragHost
{
	TUiContext Ui;
	TApplication App{ Ui };
	TComponentPtr<TForm> Form = MakeComponent<TForm>(TConstructionContext(Ui));
	int Starts = 0, Ends = 0, Escapes = 0, Cancels = 0;
	TDragEffect Result = TDragEffect::Move;

	template<class T>
	T& Source()
	{
		auto& C = Form->Create<T>();
		C.Parent = Form.get();
		C.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 120 });
		C.DragMode = TDragMode::Automatic;
		C.GetOnStartDrag().BindRuntime(*Form,
			[&](TComponent&, TDragObject&)
			{
				++Starts;
			});
		C.GetOnEndDrag().BindRuntime(*Form,
			[&](TComponent&, TDragObject& D)
			{
				++Ends;
				Result = D.Effect;
			});
		auto& Button = Form->Create<TButton>();
		Button.Parent = Form.get();
		Button.SetGeometry(TChildGeometry{ { 220, 0 }, 70, 26 });
		Button.GetOnClick().BindRuntime(*Form,
			[&](TComponent&)
			{
				++Cancels;
			});
		Form->SetCancelButton(TComponentRef<TButton>(Button));
		Form->KeyPreview = true;
		Form->GetOnKeyDown().BindRuntime(*Form,
			[&](TComponent&, TKeyEventArgs& K)
			{
				if (K.Key == VK_ESCAPE)
					++Escapes;
			});
		return C;
	}

	void Show(TWinControl& C)
	{
		Form->Show(SW_SHOWNORMAL);
		App.ProcessMessages();
		SetFocus(C.GetHandle());
	}

	void Escape(HWND W, LPARAM At)
	{
		CHECK(Starts == 1 && GetCapture() == W);
		CHECK(PostMessageW(W, WM_KEYDOWN, VK_ESCAPE, 1));
		CHECK(PostMessageW(W, WM_KEYUP, VK_ESCAPE, 0xc0000001));
		App.ProcessMessages();
		CHECK(Ends == 1 && Result == TDragEffect::None && !GetCapture() && !Cancels && !Escapes);
		NativeSendMessage(W, WM_LBUTTONUP, 0, At);
		CHECK(!App.GetLastException());
	}

	static LPARAM Row(HWND W, int Index)
	{
		RECT R{};
		CHECK(NativeSendMessage(W, LB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&R)) != LB_ERR);
		return MAKELPARAM(R.left + 4, (R.top + R.bottom) / 2);
	}
};

enum class TDragBegin
{
	Automatic,
	AfterDown,
	InDown,
	InMove
};

template<class T>
void DragListPress(TDragBegin Begin = TDragBegin::Automatic)
{
	TDragHost F;
	auto& C = F.Source<T>();
	const std::wstring_view Labels[]{ L"Zero", L"One", L"Two" };
	if constexpr (std::same_as<T, TDirectoryListBox> || std::same_as<T, TFileListBox>)
	{
		std::wstring Path(32768, L'\0');
		Path.resize(GetModuleFileNameW(nullptr, Path.data(), static_cast<DWORD>(Path.size())));
		C.SetDirectory(std::filesystem::path(Path).parent_path());
	}
	else
		C.SetItems(Labels, 0);
	C.DragMode = Begin == TDragBegin::Automatic ? TDragMode::Automatic : TDragMode::Manual;
	F.Show(C);
	C.SetSelectedIndex(0);
	const auto W = C.GetHandle();
	const auto At = F.Row(W, 1);
	int Changes = 0, Clicks = 0;
	bool Right = true;
	C.GetOnSelectionChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Changes;
			Right &= !F.Starts && C.GetCurrentIndex() == 1;
		});
	C.GetOnClick().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Clicks;
		});
	C.GetOnMouseDown().BindRuntime(*F.Form,
		[&](TComponent&, const TMouseEventArgs&)
		{
			Right &= C.GetCurrentIndex() == 1 && C.IsCurrentSelected(1) && C.GetCurrentSelectedCount() == 1;
			if (Begin == TDragBegin::InDown)
				C.BeginDrag(false);
		});
	C.GetOnMouseMove().BindRuntime(*F.Form,
		[&](TComponent&, const TMouseMoveArgs& M)
		{
			if (Begin == TDragBegin::InMove && HasShiftState(M.Shift, TShiftState::LeftButton))
				C.BeginDrag(false);
		});
	NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON, At);
	if (Begin == TDragBegin::AfterDown)
		C.BeginDrag(false);
	CHECK(C.GetCurrentIndex() == 1);
	NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, At + 40);
	CHECK(Changes == 1 && Right && !Clicks && C.GetCurrentIndex() == 1);
	F.Escape(W, At + 40);
	CHECK(Changes == 1 && !Clicks);
	if constexpr (std::same_as<T, TCheckListBox>)
		CHECK(!C.GetCheckedIndices().GetCount());
}

void DragNativePress()
{
	for (auto Begin : { TDragBegin::Automatic, TDragBegin::AfterDown, TDragBegin::InDown, TDragBegin::InMove })
		DragListPress<TListBox>(Begin);
	DragListPress<TCheckListBox>();
	DragListPress<TFileListBox>();
	DragListPress<TDirectoryListBox>();
	{
		TDragHost F;
		auto& C = F.Source<TColorListBox>();
		C.ShowCustomColor = false;
		C.Selected = C.GetColor(0);
		F.Show(C);
		const auto W = C.GetHandle();
		const auto At = F.Row(W, 2);
		NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON, At);
		NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, At + 40);
		CHECK(C.GetSelected() == C.GetColor(2));
		F.Escape(W, At + 40);
	}
	for (bool Auto : { true, false })
	{
		TDragHost F;
		auto& C = F.Source<TButton>();
		int Clicks = 0;
		C.GetOnClick().BindRuntime(*F.Form,
			[&](TComponent&)
			{
				++Clicks;
			});
		if (!Auto)
		{
			C.DragMode = TDragMode::Manual;
			C.GetOnMouseDown().BindRuntime(*F.Form,
				[&](TComponent&, const TMouseEventArgs&)
				{
					C.BeginDrag(false);
				});
		}
		F.Show(C);
		const auto W = C.GetHandle();
		NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(4, 4));
		NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(44, 4));
		F.Escape(W, MAKELPARAM(44, 4));
		CHECK(!Clicks);
	}
	{
		TDragHost F;
		auto& C = F.Source<TListBox>();
		C.SelectionMode = TSelectionMode::MultiExtended;
		const std::wstring_view Labels[]{ L"Zero", L"One", L"Two" };
		const TIndexSet Initial{ 0, 2 };
		C.SetItems(Labels, Initial);
		C.AllowDrop = true;
		F.Show(C);
		const auto W = C.GetHandle();
		const auto At = F.Row(W, 2);
		int Overs = 0;
		TShiftState Shift{};
		C.GetOnDragOver().BindRuntime(*F.Form,
			[&](TComponent&, TDragArgs& A)
			{
				++Overs;
				Shift = A.Shift;
				A.Effect = HasShiftState(Shift, TShiftState::Control) ? TDragEffect::Copy : TDragEffect::Move;
			});
		NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON, At);
		NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, At + 40);
		CHECK(Overs == 1 && C.GetCurrentIndices() == Initial);
		for (const auto& [Key, Flag] : std::array{
				 std::pair{ VK_CONTROL, TShiftState::Control }, std::pair{ VK_SHIFT, TShiftState::Shift }, std::pair{ VK_MENU, TShiftState::Alt } })
		{
			const int Before = Overs;
			NativeSendMessage(W, Key == VK_MENU ? WM_SYSKEYDOWN : WM_KEYDOWN, Key, 1);
			CHECK(Overs == Before + 1 && HasShiftState(Shift, Flag));
			NativeSendMessage(W, Key == VK_MENU ? WM_SYSKEYUP : WM_KEYUP, Key, 0xc0000001);
			CHECK(Overs == Before + 2 && !HasShiftState(Shift, Flag));
		}
		F.Escape(W, At + 40);
		for (const auto Modifier : { MK_CONTROL, MK_SHIFT })
		{
			NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON | Modifier, At);
			NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON | Modifier, At + 40);
			NativeSendMessage(W, WM_LBUTTONUP, Modifier, At + 40);
			CHECK(F.Starts == 1 && !GetCapture());
		}
	}
	{
		TDragHost F;
		auto& C = F.Source<TTreeView>();
		auto& A = C.AddNode({}, L"First");
		auto& B = C.AddNode({}, L"Second");
		C.SetSelectedNode(TComponentRef<TTreeNode>(A));
		F.Show(C);
		const auto W = C.GetHandle();
		auto Item = TreeView_GetNextSibling(W, TreeView_GetRoot(W));
		RECT R{};
		CHECK(TreeView_GetItemRect(W, Item, &R, TRUE));
		const auto At = MAKELPARAM(R.left + 5, (R.top + R.bottom) / 2);
		NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON, At);
		NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, At + 65);
		CHECK(C.GetSelectedNode().Get() == &B);
		F.Escape(W, At + 65);
	}
	{
		TDragHost F;
		auto& C = F.Source<TListView>();
		C.SetShowColumnHeaders(false);
		C.SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Caption", 150 } }),
			TListItemCollection(std::array{ TListViewItem{ "a", L"First" }, TListViewItem{ "b", L"Second" } }), {});
		C.SetSelectedKey("a");
		F.Show(C);
		const auto W = C.GetHandle();
		RECT R{};
		CHECK(ListView_GetItemRect(W, 1, &R, LVIR_LABEL));
		const auto At = MAKELPARAM(R.left + 5, (R.top + R.bottom) / 2);
		CHECK(PostMessageW(W, WM_MOUSEMOVE, MK_LBUTTON, At + 65));
		CHECK(PostMessageW(W, WM_LBUTTONUP, 0, At + 65));
		NativeSendMessage(W, WM_LBUTTONDOWN, MK_LBUTTON, At);
		MSG Pending{};
		PeekMessageW(&Pending, W, WM_LBUTTONUP, WM_LBUTTONUP, PM_REMOVE);
		CHECK(C.GetSelectedKey() == "b");
		F.Escape(W, At + 65);
	}
}

void DragAcrossHeader()
{
	TFixture F;
	auto& List = F.Add<TListView>();
	List.SetData(TListColumnCollection(std::array{ TListViewColumn{ L"Caption", 140 } }),
		TListItemCollection(std::array{ TListViewItem{ "one", L"First" }, TListViewItem{ "two", L"Second" } }), {});
	List.SetSelectedKey("one");
	List.ItemDragMode = TListItemDragMode::Automatic;
	List.AllowDrop = true;
	int Enters = 0, Drops = 0;
	List.GetOnDragEnter().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& A)
		{
			++Enters;
			A.Effect = TDragEffect::Copy;
		});
	List.GetOnDragDrop().BindRuntime(*F.Form,
		[&](TComponent&, TDragArgs& A)
		{
			CHECK(A.Effect == TDragEffect::Copy && A.DropPosition.Mode == TDropMode::Insert && A.DropPosition.Index == 1);
			++Drops;
		});
	F.Form->Show(SW_SHOWNORMAL);
	F.App.ProcessMessages();
	const auto W = List.GetHandle();
	const int Y = List.GetItemRect("two")->Top + 2;
	CHECK(IsWindowVisible(ListView_GetHeader(W)));
	NMLISTVIEW Begin{};
	Begin.hdr = { W, List.GetControlId(), LVN_BEGINDRAG };
	Begin.ptAction = { 8, Y };
	NativeSendMessage(GetParent(W), WM_NOTIFY, Begin.hdr.idFrom, reinterpret_cast<LPARAM>(&Begin));
	NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(8, Y));
	NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(8, 4));
	CHECK(GetCursor() == LoadCursorW(nullptr, IDC_NO));
	NativeSendMessage(W, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(8, Y));
	CHECK(GetCursor() == LoadCursorW(nullptr, IDC_ARROW));
	NativeSendMessage(W, WM_LBUTTONUP, 0, MAKELPARAM(8, Y));
	CHECK(Enters == 1 && Drops == 1);
	auto* Target = Detail::RegisteredDropTarget(List);
	TTestDropData Data;
	POINT Row{ 8, Y }, Heading{ 8, 4 };
	ClientToScreen(W, &Row);
	ClientToScreen(W, &Heading);
	DWORD E = DROPEFFECT_COPY;
	CHECK(Target->DragEnter(&Data, MK_LBUTTON, { Row.x, Row.y }, &E) == S_OK && E == DROPEFFECT_COPY);
	CHECK(Target->DragOver(MK_LBUTTON, { Heading.x, Heading.y }, &E) == S_OK && E == DROPEFFECT_NONE);
	E = DROPEFFECT_COPY;
	CHECK(Target->DragOver(MK_LBUTTON, { Row.x, Row.y }, &E) == S_OK && E == DROPEFFECT_COPY);
	E = DROPEFFECT_COPY;
	CHECK(Target->Drop(&Data, 0, { Row.x, Row.y }, &E) == S_OK && E == DROPEFFECT_COPY);
	CHECK(Enters == 2 && Drops == 2);
}
