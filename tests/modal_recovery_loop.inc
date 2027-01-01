struct TModalRecoveryLoop
{
	TDesignerShell& Shell;
	bool Posted = false, Checked = false;
	unsigned Phase = 0;
	static constexpr UINT MessageId = WM_APP + 0x7F3;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
	{
		auto& R = *reinterpret_cast<TModalRecoveryLoop*>(P);
		if (M == MessageId)
		{
			if (!R.Phase++)
			{
				CHECK(PostMessageW(W, MessageId, 0, 0));
				return 0;
			}
			auto& Bar = RequireComponent<TToolBar>(R.Shell, "Toolbar");
			CHECK(Bar.HandleAllocated() && Bar.GetItemCount() > 0 &&
				NativeSendMessage(Bar.GetHandle(), TB_BUTTONCOUNT, 0, 0) == static_cast<LRESULT>(Bar.GetItemCount()));
			CHECK(Access::Ready(R.Shell));
			CHECK(Access::RecoveryLayoutSettled(R.Shell));
			CHECK(!Detail::TCommandTestAccess::Pending(R.Shell));
			R.Checked = true;
			PostQuitMessage(73703);
			return 0;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(W, Message, Id);
		return DefSubclassProc(W, M, A, B);
	}
};

void DriveModalRecovery(TApplication& App, TDesignerShell& Shell)
{
	TModalRecoveryLoop R{ Shell };
	auto& A = Shell.GetActionList().Get()->Add();
	A.Name = "RecoveryIdleReceipt";
	A.GetOnUpdate().BindRuntime(Shell,
		[&](TComponent&)
		{
			if (!R.Posted)
			{
				R.Posted = true;
				CHECK(PostMessageW(Shell.GetHandle(), TModalRecoveryLoop::MessageId, 0, 0));
			}
		});
	CHECK(SetWindowSubclass(Shell.GetHandle(), TModalRecoveryLoop::Message, 0x7F3, reinterpret_cast<DWORD_PTR>(&R)));
	CHECK(App.Run(Shell) == 73703 && R.Checked && !App.GetLastException());
	A.GetOnUpdate().Clear();
	Shell.GetActionList().Get()->Erase(A);
}
