bool RealizationFailApply = false, RealizationFault = false;

void RealizationOrderFault(bool Apply)
{
	if (Apply != RealizationFailApply || RealizationFault)
		return;
	RealizationFault = true;
	if (Apply)
		throw std::runtime_error("injected native visual order");
}

struct TRealizationRecovery
{
	TForm& Form;
	HWND Parent, First, Second;
	TButton* Child = nullptr;
	bool Checked = false;
	unsigned Phase = 0;
	static constexpr UINT MessageId = WM_APP + 0x7E2;

	static LRESULT CALLBACK Message(HWND W, UINT M, WPARAM A, LPARAM B, UINT_PTR Id, DWORD_PTR P)
	{
		auto& R = *reinterpret_cast<TRealizationRecovery*>(P);
		if (M == MessageId)
		{
			if (!R.Phase++)
			{
				R.Child = &R.Form.Create<TButton>();
				R.Child->Name = "NewChild";
				R.Child->Parent = &R.Form;
				RealizationFault = false;
				Detail::TLayoutTestAccess::BeforeZOrder(&R.Form, RealizationOrderFault);
				bool Refused = false;
				{
					try
					{
						R.Child->Realize();
					}
					catch (const std::bad_alloc&)
					{
						CHECK(!RealizationFailApply);
						Refused = true;
					}
					catch (const std::runtime_error& E)
					{
						CHECK(RealizationFailApply && std::string_view(E.what()) == "injected native visual order");
						Refused = true;
					}
				}
				Detail::TLayoutTestAccess::BeforeZOrder(nullptr, nullptr);
				CHECK(Refused && RealizationFault && R.Form.GetHandle() == R.Parent && IsWindow(R.First) && IsWindow(R.Second) &&
					!R.Child->HandleAllocated());
				CHECK(Detail::TLayoutTestAccess::ZOrderStale(R.Form) == RealizationFailApply);
				CHECK(PostMessageW(W, MessageId, 0, 0));
				return 0;
			}
			if (R.Phase == 2)
			{
				CHECK(PostMessageW(W, MessageId, 0, 0));
				return 0;
			}
			CHECK(R.Form.GetHandle() == R.Parent && !R.Child->HandleAllocated());
			const std::array<TControl*, 3> Expected{ &R.Form.GetControl(0), &R.Form.GetControl(1), R.Child };
			CheckOrder(R.Form, Expected);
			CHECK(!Detail::TLayoutTestAccess::ZOrderStale(R.Form));
			R.Checked = true;
			PostQuitMessage(73704);
			return 0;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(W, Message, Id);
		return DefSubclassProc(W, M, A, B);
	}
};

void ModalSetupFailure()
{
	for (bool Existing : { false, true })
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
		RealizeHost(*Owner, TDesktopPolicy::Hidden);
		const auto OwnerWindow = Owner->GetHandle();
		auto Dialog = MakeComponent<TForm>(TConstructionContext(Ui));
		Dialog->Visible = false;
		Dialog->SetWindowOwner(TComponentRef<TForm>(*Owner));
		if (Existing)
			Dialog->Realize();
		const auto Before = Detail::TFormTestAccess::Counts(*Owner);
		Detail::TFormTestAccess::BeforeModalLoop(+[](TForm& F)
			{
				CHECK(F.GetDialogActive() && F.HandleAllocated() && !IsWindowEnabled(F.GetWindowOwnerReference().Get()->GetHandle()));
				throw std::runtime_error("modal setup failure");
			});
		bool Refused = false;
		try
		{
			Dialog->ShowModal(*Owner, SW_HIDE);
		}
		catch (const std::runtime_error& E)
		{
			Refused = true;
			CHECK(std::string_view(E.what()) == "modal setup failure");
		}
		const auto After = Detail::TFormTestAccess::Counts(*Owner);
		CHECK(Refused && !App.GetLastException() && !Dialog->GetDialogActive() && Owner->GetHandle() == OwnerWindow && IsWindowEnabled(OwnerWindow));
		CHECK(After.ModalFrames == Before.ModalFrames && After.EnableLeases == Before.EnableLeases);
		CHECK(!Dialog->HandleAllocated());
		Detail::TFormTestAccess::BeforeModalLoop(+[](TForm& F)
			{
				F.FinishModal(TModalResult::Cancelled);
			});
		CHECK(Dialog->ShowModal(*Owner, SW_HIDE) == TModalResult::Cancelled && !App.GetLastException() && IsWindowEnabled(OwnerWindow));
	}
}

void ModalSetupEditorReuse()
{
	TUiContext Ui;
	TApplication App(Ui);
	TNativeCallbackScope Callbacks;
	Callbacks.Enter(App);
	auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
	RealizeHost(*Owner, TDesktopPolicy::Hidden);
	auto Dialog = MakeComponent<TStringListDialog>(TConstructionContext(Ui));
	TStringListDialogOptions Options;
	Detail::TFormTestAccess::BeforeModalLoop(+[](TForm&)
		{
			throw std::runtime_error("editor modal setup failure");
		});
	bool Refused = false;
	try
	{
		Dialog->Execute(*Owner, Options, SW_HIDE);
	}
	catch (const std::runtime_error& E)
	{
		Refused = true;
		CHECK(std::string_view(E.what()) == "editor modal setup failure");
	}
	CHECK(Refused && !Dialog->HandleAllocated() && !Dialog->GetDialogActive() && !App.GetLastException() && IsWindowEnabled(Owner->GetHandle()));
	for (unsigned I = 0; I < 2; ++I)
	{
		Detail::TStringListDialogAccess::Opened(+[](TStringListDialog& D)
			{
				D.FinishModal(TModalResult::Cancelled);
			});
		CHECK(Dialog->Execute(*Owner, Options, SW_HIDE).Result == TModalResult::Cancelled);
		CHECK(!Dialog->HandleAllocated() && !App.GetLastException() && IsWindowEnabled(Owner->GetHandle()));
	}
	Detail::TStringListDialogAccess::Opened(nullptr);
}
