constexpr UINT CheckedEditorRun = WM_APP + 0xE7A;
thread_local std::function<void(TForm&)> CheckedItemsActor;

LRESULT CALLBACK CheckedEditorMessage(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
{
	if (Message == WM_NCDESTROY || Message == CheckedEditorRun)
	{
		if (!Detail::RemoveModalPublicationSubclass<CheckedEditorMessage>(Window, Id))
			std::terminate();
		if (Message == CheckedEditorRun)
		{
			CheckedItemsActor(*reinterpret_cast<TForm*>(Data));
			return 0;
		}
	}
	return DefSubclassProc(Window, Message, W, L);
}

template<class TFixtureType, class TActor>
void EditCheckedItems(TFixtureType& F, std::string_view Field, TActor Actor)
{
	unsigned Opened = 0;
	std::exception_ptr Failure;
	CheckedItemsActor = [&](TForm& Dialog)
	{
		TModalCompletion Completion(Dialog);
		++Opened;
		try
		{
			CHECK(Dialog.GetDialogActive() && !IsWindowVisible(Dialog.GetHandle()));
			CHECK(Dialog.GetWindowOwnerReference().Get() == F.Shell.get() && !IsWindowEnabled(F.Shell->GetHandle()));
			Actor(Dialog);
		}
		catch (...)
		{
			Failure = std::current_exception();
		}
	};

	struct TRestore
	{
		~TRestore()
		{
			Detail::TFormTestAccess::BeforeModalLoop(nullptr);
			CheckedItemsActor = {};
		}
	} Restore;

	Detail::TFormTestAccess::BeforeModalLoop(+[](TForm& Dialog)
		{
			if (!Detail::SetModalPublicationSubclass<CheckedEditorMessage>(
					Dialog.GetHandle(), CheckedEditorRun, reinterpret_cast<DWORD_PTR>(&Dialog)))
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Install checked editor test actor");
			if (!PostMessageW(Dialog.GetHandle(), CheckedEditorRun, 0, 0))
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Queue checked editor test actor");
		});
	auto& Grid = F.Grid(Field);
	CHECK(Grid.SelectRow(F.RowKey(Field)) && Grid.BeginEdit());
	if (Failure)
		std::rethrow_exception(Failure);
	CHECK(Opened == 1);
	Access::Settle(*F.Shell);
}

void CheckedEditorButton(TForm& Dialog, std::string_view Name)
{
	NativeSendMessage(RequireComponent<TWinControl>(Dialog, Name).GetHandle(), BM_CLICK, 0, 0);
}

void AddCheckedEditorRows(TForm& Dialog)
{
	for (const auto* Label : { L"Duplicate", L"Duplicate", L"" })
	{
		CheckedEditorButton(Dialog, "Add");
		const auto Edit = RequireComponent<TTextEdit>(Dialog, "ItemLabel").GetHandle();
		NativeSendMessage(Edit, EM_SETSEL, 0, -1);
		NativeSendMessage(Edit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Label));
	}
}

void ChooseCheckedEditorRow(TForm& Dialog, std::size_t Index)
{
	auto& Rows = RequireComponent<TCheckListBox>(Dialog, "Rows");
	CHECK(NativeSendMessage(Rows.GetHandle(), LB_SETCURSEL, Index, 0) == static_cast<LRESULT>(Index));
	NativeSendMessage(
		Dialog.GetHandle(), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(Rows.GetHandle()), LBN_SELCHANGE), reinterpret_cast<LPARAM>(Rows.GetHandle()));
	CHECK(Rows.GetCurrentIndex() == Index);
}

void ToggleCheckedEditorRow(TForm& Dialog)
{
	NativeSendMessage(RequireComponent<TCheckListBox>(Dialog, "Rows").GetHandle(), WM_KEYDOWN, VK_SPACE, 1);
}
