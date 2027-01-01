struct TPageNativeMutationTrace
{
	HWND Window;
	unsigned Inserts = 0, Changes = 0, Deletes = 0, Resets = 0;
	bool Installed = true;
	std::array<int, 16> Deleted{};

	explicit TPageNativeMutationTrace(HWND Value)
		: Window(Value)
	{
		CHECK(SetWindowSubclass(Window, Hook, 478, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TPageNativeMutationTrace()
	{
		if (Installed)
			CHECK(RemoveWindowSubclass(Window, Hook, 478));
	}

	void Clear()
	{
		Inserts = Changes = Deletes = Resets = 0;
	}

	static LRESULT CALLBACK Hook(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& State = *reinterpret_cast<TPageNativeMutationTrace*>(Data);
		if (Message == TCM_INSERTITEMW)
			++State.Inserts;
		if (Message == TCM_SETITEMW)
			++State.Changes;
		if (Message == TCM_DELETEALLITEMS)
			++State.Resets;
		if (Message == TCM_DELETEITEM)
		{
			if (State.Deletes < State.Deleted.size())
				State.Deleted[State.Deletes] = static_cast<int>(W);
			++State.Deletes;
		}
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == WM_NCDESTROY)
		{
			RemoveWindowSubclass(Window, Hook, Id);
			State.Installed = false;
		}
		return Result;
	}
};

void CheckNativePages(TPageControl& Pages)
{
	const auto Count = NativeSendMessage(Pages.GetHandle(), TCM_GETITEMCOUNT, 0, 0);
	CHECK(Count == static_cast<LRESULT>(Pages.GetPageCount()));
	for (std::size_t I = 0; I < Pages.GetPageCount(); ++I)
	{
		std::array<wchar_t, 256> Text{};
		TCITEMW Item{};
		Item.mask = TCIF_PARAM | TCIF_TEXT;
		Item.pszText = Text.data();
		Item.cchTextMax = static_cast<int>(Text.size());
		CHECK(NativeSendMessage(Pages.GetHandle(), TCM_GETITEMW, I, reinterpret_cast<LPARAM>(&Item)));
		CHECK(static_cast<TComponentId>(Item.lParam) == Pages.GetPage(I).GetIdentity() &&
			std::wstring_view(Text.data()) == Pages.GetPage(I).GetLocalCaption());
		CHECK(((GetWindowLongPtrW(Pages.GetPage(I).GetHandle(), GWL_STYLE) & WS_VISIBLE) != 0) == (Pages.GetActivePage().Get() == &Pages.GetPage(I)));
	}
	const auto Index = NativeSendMessage(Pages.GetHandle(), TCM_GETCURSEL, 0, 0);
	if (!Pages.GetActivePage())
		CHECK(Index == -1);
	else
	{
		TCITEMW Item{};
		Item.mask = TCIF_PARAM;
		CHECK(Index >= 0 && NativeSendMessage(Pages.GetHandle(), TCM_GETITEMW, Index, reinterpret_cast<LPARAM>(&Item)));
		CHECK(static_cast<TComponentId>(Item.lParam) == Pages.GetActivePage().GetIdentity());
	}
}

struct TAccessiblePageNativeDeltaTag
{
};

template<unsigned Case>
struct TAccessiblePageNestedMembershipTag
{
};

struct TAccessiblePagePendingReadTag
{
};
