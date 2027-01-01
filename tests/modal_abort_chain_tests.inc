struct TModalAbortChain
{
	inline static TModalAbortChain* Active = nullptr;
	std::array<TForm*, 3> Forms;
	TForm* Unrelated;
	unsigned Mode;

	static void Enter(TForm& Form)
	{
		Active->Step(Form);
	}

	void Step(TForm& Form)
	{
		const auto At = static_cast<std::size_t>(std::find(Forms.begin(), Forms.end(), &Form) - Forms.begin());
		CHECK(At < Forms.size());
		if (At < 2)
		{
			Detail::TFormTestAccess::BeforeModalLoop(Enter);
			const auto Result = Forms[At + 1]->ShowModal(Form, SW_HIDE);
			CHECK(Result == (Mode == 0 && At == 1 ? TModalResult::Accepted : TModalResult::Aborted));
			if (Mode == 0 && At == 0)
			{
				CHECK(!Detail::TFormTestAccess::ModalResult(Form).has_value());
				Form.FinishModal(TModalResult::Accepted);
			}
		}
		else
		{
			const auto Other = Detail::TFormTestAccess::Counts(*Unrelated);
			std::array<HWND, 3> Handles{};
			for (std::size_t I = 0; I < 3; ++I)
			{
				Handles[I] = Forms[I]->GetHandle();
				CHECK(IsWindow(Handles[I]) && !IsWindowVisible(Handles[I]));
			}
			if (Mode == 0)
				Form.FinishModal(TModalResult::Accepted);
			Detail::TFormAccess::AbortModal(*Forms[Mode == 0 ? 1 : 0]);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Forms[0]->FinishModal(TModalResult::Cancelled);
				}));
			CHECK(Detail::TFormTestAccess::ModalResult(*Forms[1]) == TModalResult::Aborted);
			CHECK(Detail::TFormTestAccess::ModalResult(*Forms[2]) == (Mode == 0 ? TModalResult::Accepted : TModalResult::Aborted));
			if (Mode == 0)
				CHECK(!Detail::TFormTestAccess::ModalResult(*Forms[0]));
			else
				CHECK(Detail::TFormTestAccess::ModalResult(*Forms[0]) == TModalResult::Aborted);
			for (std::size_t I = 0; I < 3; ++I)
				CHECK(IsWindow(Handles[I]) && Forms[I]->GetHandle() == Handles[I]);
			const auto After = Detail::TFormTestAccess::Counts(*Unrelated);
			CHECK(After.ModalFrames == Other.ModalFrames && After.EnableLeases == Other.EnableLeases && Unrelated->GetDialogActive());
		}
	}
};

void ModalAbortChain()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Owner, TDesktopPolicy::Hidden);
	TUiContext OtherUi;
	TApplication OtherApp(OtherUi);
	auto Other = MakeComponent<TForm>(TConstructionContext(OtherUi));
	Other->Visible = false;
	Other->Realize();
	const auto OtherWindow = Other->GetHandle();
	TNativeDialogLease OtherLease(*Other);
	const auto Before = Detail::TFormTestAccess::Counts(*Owner);
	CHECK(Throws<std::logic_error>(
		[&]
		{
			Detail::TFormAccess::AbortModal(*Owner);
		}));
	for (unsigned Mode = 0; Mode < 2; ++Mode)
	{
		std::array<TComponentPtr<TForm>, 3> Forms;
		for (auto& Form : Forms)
		{
			Form = MakeComponent<TForm>(TConstructionContext(Ui));
			Form->Visible = false;
		}
		TModalAbortChain Chain{ { Forms[0].get(), Forms[1].get(), Forms[2].get() }, Other.get(), Mode };
		TModalAbortChain::Active = &Chain;
		Detail::TFormTestAccess::BeforeModalLoop(TModalAbortChain::Enter);
		const auto Result = Forms[0]->ShowModal(*Owner, SW_HIDE);
		Detail::TFormTestAccess::BeforeModalLoop(nullptr);
		TModalAbortChain::Active = nullptr;
		CHECK(Result == (Mode == 0 ? TModalResult::Accepted : TModalResult::Aborted));
		const auto After = Detail::TFormTestAccess::Counts(*Owner);
		CHECK(After.ModalFrames == Before.ModalFrames && After.EnableLeases == Before.EnableLeases);
		CHECK(IsWindowEnabled(Owner->GetHandle()) && !Owner->GetDialogActive());
		CHECK(Other->GetHandle() == OtherWindow && Other->GetDialogActive() && !IsWindowVisible(OtherWindow) && !OtherApp.GetLastException());
	}
	CHECK(!App.GetLastException());
	std::puts(
		"MODAL_ABORT_CHAIN three_frames=1 suffix_only=1 recorded_result_preserved=1 strict_finish=1 windows_preserved_until_unwind=1 leases_restored=1 unrelated_context=1 absent_frame_refused=1");
}
