struct TDeferredOutputReceipt
{
	TDesignerShell& Shell;
	std::exception_ptr Error;
	HWND Window;
	unsigned Calls = 0;

	explicit TDeferredOutputReceipt(TDesignerShell& S, TStatusBar& Bar)
		: Shell(S)
		, Error(std::make_exception_ptr(std::runtime_error("during receipt")))
		, Window(Bar.GetHandle())
	{
		CHECK(SetWindowSubclass(Window, Message, reinterpret_cast<UINT_PTR>(this), reinterpret_cast<DWORD_PTR>(this)));
	}

	~TDeferredOutputReceipt()
	{
		if (Window)
			CHECK(RemoveWindowSubclass(Window, Message, reinterpret_cast<UINT_PTR>(this)));
	}

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& R = *reinterpret_cast<TDeferredOutputReceipt*>(Data);
		const auto Result = DefSubclassProc(W, M, A, B);
		if (M == SB_SETTEXTW && LOWORD(A) == 3 && !R.Calls)
		{
			++R.Calls;
			TDeferredForms::RaiseDeferred(R.Shell, R.Error, TDeferredFailureSource::Status);
		}
		if (M == WM_NCDESTROY)
		{
			RemoveWindowSubclass(W, Message, Id);
			R.Window = nullptr;
		}
		return Result;
	}
};

void DesignerDeferredOutputReentry()
{
	for (const bool Saturated : { false, true })
	{
		TFixture F;
		auto& S = *F.Shell;
		DeferredDesignerPump(S,
			[]
			{
				return true;
			});
		auto& Bar = F.Control<TStatusBar>("StatusBar");
		F.Click(K::Pointer);
		const auto Current = F.Status();
		Bar.SetPanelText(3, L"Stale hint before current presentation");
		const auto Before = Access::DeferredReceipts(S, TDeferredFailureSource::Status);
		const auto Original = std::make_exception_ptr(std::runtime_error("before receipt"));
		TDeferredForms::RaiseDeferred(S, Original, TDeferredFailureSource::Status);
		if (Saturated)
			Access::DeferredRepeatCount(S, 6, UINT64_MAX);
		{
			TDeferredOutputReceipt Receipt(S, Bar);
			Access::RenderDeferredOutput(S);
			CHECK(Receipt.Calls == 1);
		}
		CHECK(Access::DeferredStatusPending(S));
		CHECK(Access::DeferredOutputDirty(S));
		CHECK(Access::DeferredReceipts(S, TDeferredFailureSource::Status) == (Saturated ? UINT64_MAX : Before + 2));
		CHECK(Bar.GetPanel(3).Text == Current && !Access::StatusIsError(S));
		CHECK(Bar.GetPanel(3).Text.find(L"during receipt") == std::wstring::npos);
		CHECK(Access::DeferredDetails(S).find(L"during receipt") != std::wstring::npos);
		DeferredDesignerPump(S,
			[&]
			{
				return !Access::DeferredOutputDirty(S);
			});
		CHECK(!Access::DeferredStatusPending(S));
		CHECK(Bar.GetPanel(3).Text == Current && !Access::StatusIsError(S));
		CHECK(Bar.GetPanel(3).Text.find(L"before receipt") == std::wstring::npos);
		CHECK(Access::DeferredDetails(S).find(L"during receipt") != std::wstring::npos);
		CHECK(!F.App.GetLastException());
		if (Saturated)
			Access::DeferredRepeatCount(S, 6, Before + 2);
	}
}
