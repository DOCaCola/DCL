namespace Detail
{
	namespace
	{
		thread_local TTaskbarTestAccess::TCreate TaskbarFactory = nullptr;
		constexpr std::array TaskbarStates{ TBPF_NOPROGRESS, TBPF_INDETERMINATE, TBPF_NORMAL, TBPF_ERROR, TBPF_PAUSED };

		void CheckTaskbarState(std::int64_t Value)
		{
			if (Value < 0 || Value >= static_cast<std::int64_t>(TaskbarStates.size()))
				throw std::invalid_argument("Invalid taskbar progress state.");
		}

		void CheckOverlayHint(std::wstring_view Value)
		{
			if (Value.find(wchar_t{}) != Value.npos)
				throw std::invalid_argument("Invalid taskbar overlay description.");
		}

		bool TaskbarOwnerAllowed(const TComponent& Owner)
		{
			if (!Owner.GetClassIdentity().IsA(TForm::StaticIdentity()))
				return false;
			for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
				if (Owner.GetComponent(I).GetClassIdentity().IsA(TTaskbar::StaticIdentity()))
					return false;
			return true;
		}
	}

	void TTaskbarTestAccess::SetFactory(TCreate Create) noexcept
	{
		TaskbarFactory = Create;
	}

	struct TTaskbarState final : TTaskbarClient
	{
		explicit TTaskbarState(TTaskbar& Bar)
			: Component(Bar)
		{
			if (Bar.GetMode() == TCreationMode::Runtime)
			{
				Session = TNativeSession::Acquire(Bar.GetContext());
				Session->ObserveReadiness();
				Session->Taskbars.push_back(this);
			}
		}

		TTaskbar& Component;
		std::shared_ptr<TNativeSession> Session;
		TComponentRef<TForm> Owner;
		Microsoft::WRL::ComPtr<ITaskbarList3> Shell;
		HWND Window = nullptr;
		TTaskbarProgressState State{};
		std::int64_t Maximum = 0, Value = 0;
		TImageCollection Icon;
		std::wstring Hint;

		void Progress()
		{
			if (!Shell)
				return;
			// A value can turn an indeterminate bar into a normal one. Set the state last.
			if (State != TTaskbarProgressState::None && State != TTaskbarProgressState::Indeterminate)
				Shell->SetProgressValue(Window, Value, std::max<std::int64_t>(1, Maximum));
			Shell->SetProgressState(Window, TaskbarStates[static_cast<std::size_t>(State)]);
		}

		void Overlay()
		{
			if (!Shell)
				return;
			TOwnedTrayIcon Image;
			if (Icon.GetCount())
				Image = ProjectTrayIcon(Icon, TDpi(GetDpiForWindow(Window)));
			Shell->SetOverlayIcon(Window, Image.get(), Image ? Hint.c_str() : nullptr);
		}

		void DpiChanged(TForm& Form) override
		{
			if (Owner.Get() == &Form && Icon.GetCount())
				Overlay();
		}

		void Refresh(TForm* Recreated) noexcept override
		{
			auto* Form = Component.IsApplicationReady() ? static_cast<TForm*>(Component.GetOwner()) : nullptr;
			if (Recreated && Recreated != Form)
				return;
			const auto Button = Form ? TFormAccess::TaskbarButton(*Form) : nullptr;
			if (!Recreated && Form == Owner.Get() && Button == Window)
				return;
			// Extraction removes just this component's decoration from a still-live button.
			if (Shell && Owner && Owner.Get() != Form && TFormAccess::TaskbarButton(*Owner.Get()) == Window)
			{
				Shell->SetProgressState(Window, TBPF_NOPROGRESS);
				Shell->SetOverlayIcon(Window, nullptr, nullptr);
			}
			Shell.Reset();
			Owner = Form ? TComponentRef<TForm>(*Form) : TComponentRef<TForm>{};
			Window = Button;
			if (!Button)
				return;
			// Explorer supplies a new button after a restart. Discard its old connection too.
			try
			{
				Microsoft::WRL::ComPtr<ITaskbarList3> List;
				auto Result = TaskbarFactory ? TaskbarFactory(List.GetAddressOf())
											 : CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(List.GetAddressOf()));
				if (SUCCEEDED(Result))
					Result = List->HrInit();
				if (FAILED(Result))
					throw std::system_error(Result, std::system_category(), "Initialize taskbar button");
				Shell = std::move(List);
				Progress();
				Overlay();
			}
			catch (...)
			{
				Session->Report(std::current_exception());
			}
		}
	};
}

TTaskbar::TTaskbar(TConstructionKey Key)
	: TComponent(Key, Detail::TaskbarOwnerAllowed)
	, State_(std::make_unique<Detail::TTaskbarState>(*this))
{
}

TTaskbar::~TTaskbar() noexcept = default;

void TTaskbar::PrepareDisposal() noexcept
{
	if (auto& Session = State_->Session)
		std::erase(Session->Taskbars, State_.get());
	TComponent::PrepareDisposal();
}

TTaskbarProgressState TTaskbar::GetProgressState() const
{
	GetContext().CheckThread();
	return State_->State;
}

void TTaskbar::SetProgressState(TTaskbarProgressState Value)
{
	CheckMutable();
	Detail::CheckTaskbarState(static_cast<std::int64_t>(Value));
	if (std::exchange(State_->State, Value) != Value)
		State_->Progress();
}

std::int64_t TTaskbar::GetProgressMaxValue() const
{
	GetContext().CheckThread();
	return State_->Maximum;
}

std::int64_t TTaskbar::GetProgressValue() const
{
	GetContext().CheckThread();
	return State_->Value;
}

void TTaskbar::SetProgressRange(std::int64_t Maximum, std::int64_t Value)
{
	CheckMutable();
	Maximum = std::max<std::int64_t>(0, Maximum);
	Value = std::clamp<std::int64_t>(Value, 0, Maximum);
	if (Maximum == State_->Maximum && Value == State_->Value)
		return;
	State_->Maximum = Maximum;
	State_->Value = Value;
	State_->Progress();
}

void TTaskbar::SetProgressMaxValue(std::int64_t Value)
{
	SetProgressRange(Value, GetProgressValue());
}

void TTaskbar::SetProgressValue(std::int64_t Value)
{
	SetProgressRange(GetProgressMaxValue(), Value);
}

void TCompiledFormWrites::TaskbarRange(TTaskbar& Bar, std::int64_t Maximum, std::int64_t Value)
{
	Bar.SetProgressRange(Maximum, Value);
}

TImageCollection TTaskbar::GetOverlayIcon() const
{
	GetContext().CheckThread();
	return State_->Icon;
}

void TTaskbar::SetOverlayIcon(const TImageCollection& Value)
{
	CheckMutable();
	Detail::ValidateSingleIcon(Value);
	if (Value == State_->Icon)
		return;
	State_->Icon = Value;
	State_->Overlay();
}

std::wstring_view TTaskbar::GetOverlayHint() const
{
	GetContext().CheckThread();
	return State_->Hint;
}

void TTaskbar::SetOverlayHint(std::wstring_view Value)
{
	CheckMutable();
	Detail::CheckOverlayHint(Value);
	if (Value == State_->Hint)
		return;
	State_->Hint = Value;
	if (State_->Icon.GetCount())
		State_->Overlay();
}

const TClassIdentity& TTaskbar::StaticIdentity()
{
	static const TClassIdentity Identity("TTaskbar", &TComponent::StaticIdentity());
	return Identity;
}

const TClassIdentity& TTaskbar::GetClassIdentity() const
{
	return StaticIdentity();
}
