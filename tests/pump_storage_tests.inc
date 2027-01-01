using TPumpAccess = Detail::TFormTestAccess;

struct TPumpNoop
{
	static constexpr UINT MessageId = WM_APP + 0x7E3;
	unsigned Calls = 0;
	WPARAM W = 0;
	LPARAM L = 0;

	static LRESULT CALLBACK Message(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& P = *reinterpret_cast<TPumpNoop*>(Data);
		if (M == MessageId)
		{
			++P.Calls;
			P.W = W;
			P.L = L;
			return 0;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(H, Message, Id);
		return DefSubclassProc(H, M, W, L);
	}
};

void PumpActionMembership()
{
	TUiContext Ui;
	TApplication App(Ui);
	auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
	auto& List = Form->Create<TActionList>();
	auto& First = List.Add();
	auto& Removed = List.Add();
	auto& Surviving = List.Add();
	unsigned FirstCalls = 0, RemovedCalls = 0, SurvivingCalls = 0, AddedCalls = 0;
	bool Mutate = true;
	Removed.GetOnUpdate().BindRuntime(*Form,
		[&](TComponent&)
		{
			++RemovedCalls;
		});
	Surviving.GetOnUpdate().BindRuntime(*Form,
		[&](TComponent&)
		{
			++SurvivingCalls;
		});
	First.GetOnUpdate().BindRuntime(*Form,
		[&](TComponent&)
		{
			++FirstCalls;
			if (!std::exchange(Mutate, false))
				return;
			List.Erase(Removed);
			auto& Added = List.Add();
			Added.GetOnUpdate().BindRuntime(*Form,
				[&](TComponent&)
				{
					++AddedCalls;
				});
			for (unsigned I = 0; I < 12; ++I)
			{
				auto& Extra = List.Add();
				List.Erase(Extra);
			}
			List.Update();
			CHECK(FirstCalls == 1 && RemovedCalls == 0 && SurvivingCalls == 0 && AddedCalls == 0);
		});
	List.Update();
	CHECK(FirstCalls == 1 && RemovedCalls == 0 && SurvivingCalls == 1 && AddedCalls == 0 && List.GetActionCount() == 3);
	{
		List.Update();
	}
	CHECK(FirstCalls == 2 && RemovedCalls == 0 && SurvivingCalls == 2 && AddedCalls == 1);
}
