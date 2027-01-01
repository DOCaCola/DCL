struct TAccessibleListFocusBoundary
{
	TListBox& List;
	TButton& Other;
	unsigned Mode;
	bool Fired = false, Mutation = false;
	unsigned EarlyRootReads = 0;
	std::exception_ptr Error;

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TAccessibleListFocusBoundary*>(Data);
		if (Message == LB_SETCURSEL)
			S.Mutation = true;
		if (Message == LB_GETCOUNT && !S.Mutation)
			++S.EarlyRootReads;
		if (Message == LB_GETITEMRECT && S.Mode < 2 && !S.Fired)
		{
			S.Fired = true;
			try
			{
				Detail::TFormAccess::Focus(S.Other, S.Other.GetHandle());
				if (S.Mode == 1)
					Detail::TFormAccess::Focus(S.List, S.List.GetHandle());
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Hook, Id);
		return DefSubclassProc(Window, Message, W, L);
	}
};

void AccessibilityListFocusBoundary(TPanel& Parent, TButton& Other)
{
	using Microsoft::WRL::ComPtr;
	using A = Detail::TNativeAccessibilityTestAccess;
	auto& List = Parent.Create<TListBox>();
	List.Parent = &Parent;
	List.SetGeometry(TChildGeometry{ { 5, 5 }, 170, 65 });
	const std::array<std::wstring_view, 2> Rows{ L"boundary first", L"boundary second" };
	List.SetItems(Rows, 1);
	List.Realize();
	auto Raw = NativeAccessibleRaw(List);
	ComPtr<IRawElementProviderFragment> Root, First;
	CHECK(Raw.As(&Root) == S_OK && Root->Navigate(NavigateDirection_FirstChild, &First) == S_OK && First);
	if (!First)
		throw std::runtime_error("List focus boundary item missing.");
	unsigned Changes = 0;
	List.GetOnSelectionChange().BindRuntime(List,
		[&](TComponent&)
		{
			++Changes;
		});
	for (unsigned Mode = 0; Mode < 3; ++Mode)
	{
		List.SetSelectedIndex(1);
		Detail::TFormAccess::Focus(List, List.GetHandle());
		CHECK(First->SetFocus() == S_OK && A::PendingCommands(List) == 1);
		TAccessibleListFocusBoundary State{ List, Other, Mode };
		CHECK(SetWindowSubclass(List.GetHandle(), TAccessibleListFocusBoundary::Hook, 0x7D2, reinterpret_cast<DWORD_PTR>(&State)));
		MSG M{};
		while (PeekMessageW(&M, nullptr, Detail::AccessibilityCommandMessage, Detail::AccessibilityCommandMessage, PM_REMOVE))
			DispatchMessageW(&M);
		CHECK(RemoveWindowSubclass(List.GetHandle(), TAccessibleListFocusBoundary::Hook, 0x7D2));
		CHECK(!State.Error && A::PendingCommands(List) == 0);
		if (Mode < 2)
			CHECK(State.Fired && !State.Mutation && List.GetCurrentIndex() == 1 && Changes == 0);
		else
			CHECK(!State.Fired && State.Mutation && List.GetCurrentIndex() == 0 && Changes == 1 && State.EarlyRootReads == 0);
		std::printf("ACCESSIBILITY_LIST_FOCUS_BOUNDARY_CASE mode=%u fired=%d mutation=%d root_reads_before_mutation=%u changes=%u\n", Mode,
			State.Fired, State.Mutation, State.EarlyRootReads, Changes);
	}
	Detail::TFormAccess::Focus(Other, Other.GetHandle());
	Parent.Erase(List);
	std::puts("ACCESSIBILITY_LIST_FOCUS_BOUNDARY queue_read_focus_loss_drop=1 queue_read_focus_aba_drop=1 reducer_root_read=0 current_change_once=1");
}
