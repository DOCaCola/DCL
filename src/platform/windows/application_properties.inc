namespace Detail
{
	const TApplicationProperties* FindApplicationProperties(const TForm& Form)
	{
		for (std::size_t I = 0; I < Form.GetComponentCount(); ++I)
		{
			const auto& Child = Form.GetComponent(I);
			if (Child.GetClassIdentity().IsA(TApplicationProperties::StaticIdentity()))
				return static_cast<const TApplicationProperties*>(&Child);
		}
		return nullptr;
	}

	void ValidateApplicationPropertiesOwner(const TClassDescriptor& Owner)
	{
		if (!Owner.IsA(TForm::StaticIdentity()))
			throw std::invalid_argument("Application Properties requires a form owner.");
	}

	void ValidateFormSettings(std::span<const TOwnedComponentValues> Children, const TComponentGraphView&)
	{
		// This class is final, so an unknown class cannot supply the setting.
		if (std::count_if(Children.begin(), Children.end(),
				[](const auto& Child)
				{
					return Child.GetClassNameUtf8() == TApplicationProperties::StaticIdentity().GetName();
				}) > 1)
			throw std::invalid_argument("A form can own only one Application Properties component.");
		if (std::count_if(Children.begin(), Children.end(),
				[](const auto& Child)
				{
					return Child.GetClassNameUtf8() == TTaskbar::StaticIdentity().GetName();
				}) > 1)
			throw std::invalid_argument("A form can own only one Taskbar component.");
	}

	thread_local void (*FormShowSubstitute)(HWND, int) = nullptr;

	void ShowFormWindow(HWND Window, int Command)
	{
		const auto Successor = Command == SW_HIDE || Command == SW_MINIMIZE ? TFormAccess::ActivationSuccessor(Window) : nullptr;
		if (FormShowSubstitute)
			FormShowSubstitute(Window, Command);
		else
			ShowWindow(Window, Command);
		// On a background desktop Windows can leave the minimized window active on its thread.
		if (Successor && (Command != SW_MINIMIZE || GetActiveWindow() == Window))
			TFormAccess::HandOffActivation(Window, Successor);
	}

	void TFormTestAccess::SubstituteFormShow(void (*Show)(HWND, int)) noexcept
	{
		FormShowSubstitute = Show;
	}
}

TApplicationProperties::TApplicationProperties(TConstructionKey Key)
	: TApplicationEvents(Key,
		  [](const TComponent& Candidate)
		  {
			  return Candidate.GetClassIdentity().IsA(TForm::StaticIdentity()) &&
				  !Detail::FindApplicationProperties(static_cast<const TForm&>(Candidate));
		  })
{
}

TApplicationProperties::~TApplicationProperties() noexcept = default;

TComponentRef<THTMLHelpDatabase> TApplicationProperties::GetHelpDatabase() const
{
	GetContext().CheckThread();
	return State_->HelpDatabase ? State_->HelpDatabase : TComponentRef<THTMLHelpDatabase>{};
}

void TApplicationProperties::SetHelpDatabase(TComponentRef<THTMLHelpDatabase> Value)
{
	CheckMutable();
	Detail::ValidateStoredReference(*this, Value);
	State_->HelpDatabase = Value;
}

std::wstring_view TApplication::GetTitle() const
{
	Context_.CheckThread();
	if (!Session_->ApplicationTitle)
	{
		std::wstring Path(32768, L'\0');
		const DWORD Length = GetModuleFileNameW(nullptr, Path.data(), static_cast<DWORD>(Path.size()));
		if (!Length || Length == Path.size())
			NativeError("Get application file name");
		Path.resize(Length);
		const auto Name = std::wstring_view(Path).substr(Path.find_last_of(L"\\/") + 1);
		Session_->ApplicationTitle.emplace(Name.substr(0, Name.find_last_of(L'.')));
	}
	return *Session_->ApplicationTitle;
}

void TApplication::SetTitle(std::wstring_view Value)
{
	TDispatchScope Dispatch(Context_);
	TControl::ValidateCaption(Value);
	if (GetTitle() == Value)
		return;
	Session_->ApplicationTitle->assign(Value);
	Session_->ApplicationEvents.Publish(*Session_, &TApplicationEvents::GetOnTitleChange);
}

void TApplication::Terminate()
{
	Context_.CheckThread();
	Session_->Terminate();
}

bool TApplication::GetStopOnException() const
{
	Context_.CheckThread();
	return Context_.StopOnException_;
}

void TApplication::SetStopOnException(bool Value)
{
	Context_.CheckThread();
	Context_.StopOnException_ = Value;
}

bool TApplication::GetHintShortCuts() const
{
	Context_.CheckThread();
	return Session_->HintShortCuts;
}

void TApplication::SetHintShortCuts(bool Value)
{
	Context_.CheckThread();
	Session_->HintShortCuts = Value;
}

std::wstring_view TApplicationProperties::GetTitle() const
{
	GetContext().CheckThread();
	return Title_;
}

void TApplicationProperties::SetTitle(std::wstring_view Value)
{
	CheckMutable();
	TControl::ValidateCaption(Value);
	Title_ = Value;
}

bool TApplicationProperties::GetStopOnException() const
{
	GetContext().CheckThread();
	return StopOnException_;
}

void TApplicationProperties::SetStopOnException(bool Value)
{
	CheckMutable();
	StopOnException_ = Value;
}

bool TApplicationProperties::GetHintShortCuts() const
{
	GetContext().CheckThread();
	return HintShortCuts_;
}

void TApplicationProperties::SetHintShortCuts(bool Value)
{
	CheckMutable();
	HintShortCuts_ = Value;
}

int TApplicationProperties::GetHintPause() const
{
	GetContext().CheckThread();
	return HintPause_;
}

void TApplicationProperties::SetHintPause(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("Negative hint delay.");
	HintPause_ = Value;
}

int TApplicationProperties::GetHintHidePause() const
{
	GetContext().CheckThread();
	return HintHidePause_;
}

void TApplicationProperties::SetHintHidePause(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("Negative hint delay.");
	HintHidePause_ = Value;
}

int TApplicationProperties::GetHintShortPause() const
{
	GetContext().CheckThread();
	return HintShortPause_;
}

void TApplicationProperties::SetHintShortPause(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("Negative hint delay.");
	HintShortPause_ = Value;
}

bool TApplicationProperties::GetShowMainForm() const
{
	GetContext().CheckThread();
	return ShowMainForm_;
}

void TApplicationProperties::SetShowMainForm(bool Value)
{
	CheckMutable();
	ShowMainForm_ = Value;
}

const TClassIdentity& TApplicationProperties::StaticIdentity()
{
	static const TClassIdentity Identity("TApplicationProperties", &TApplicationEvents::StaticIdentity());
	return Identity;
}

namespace Detail
{
	template<auto Field>
	std::unique_ptr<TPreparedPropertyWrite> PrepareApplicationFlag(TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		auto& Settings = DescriptorReceiver<TApplicationProperties>(O);
		return std::make_unique<TPreparedStoredField<bool>>(Settings, Settings.*Field, std::get<bool>(V.front()));
	}
}

const TClassDescriptor& TApplicationProperties::StaticClass()
{
	using C = TApplicationProperties;
	const auto Delay = []<auto Member, auto Get, auto Set>(std::string_view Name, std::wstring_view Description)
	{
		return MakeProperty<C, std::int64_t, Get, Set>(
			Name, nullptr, TPropertyRole::PersistentValue,
			[](const TPropertyValue& V)
			{
				if (Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(V)) < 0)
					throw std::out_of_range("Negative hint delay.");
			},
			Description, {},
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Settings = Detail::DescriptorReceiver<C>(O);
				return std::make_unique<Detail::TPreparedStoredField<int>>(
					Settings, Settings.*Member, Detail::CheckedIntegerCast<int>(std::get<std::int64_t>(V.front())));
			})
			.WithCategory(TPropertyCategory::Behavior);
	};
	static const TClassDescriptor Type(StaticIdentity(), &TApplicationEvents::StaticClass(),
		{ Delay.operator()<&C::HintPause_, &C::GetHintPause, &C::SetHintPause>("HintPause", L"Initial hover delay in milliseconds."),
			Delay.operator()<&C::HintHidePause_, &C::GetHintHidePause, &C::SetHintHidePause>(
				"HintHidePause", L"Hint display duration in milliseconds."),
			Delay.operator()<&C::HintShortPause_, &C::GetHintShortPause, &C::SetHintShortPause>(
				"HintShortPause", L"Delay between successive hints in milliseconds."),

			Detail::StoredReferenceProperty<TApplicationProperties, THTMLHelpDatabase, &TApplicationProperties::GetHelpDatabase,
				&TApplicationProperties::SetHelpDatabase,
				[](TApplicationProperties& C) -> auto&
				{
					return C.State_->HelpDatabase;
				}>("HelpDatabase", L"HTML help database for this form."),
			MakeProperty<C, std::wstring, &C::GetTitle, &C::SetTitle>(
				"Title", nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& Value)
				{
					TControl::ValidateCaption(std::get<std::wstring>(Value));
				},
				L"Application title at startup. Leave empty to keep the current title.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& Settings = Detail::DescriptorReceiver<C>(O);
					return std::make_unique<Detail::TPreparedStoredField<std::wstring>>(Settings, Settings.Title_, std::get<std::wstring>(V.front()));
				})
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetHintShortCuts, &C::SetHintShortCuts>("HintShortCuts", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Include action shortcut keys in short hints.", {}, Detail::PrepareApplicationFlag<&C::HintShortCuts_>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetStopOnException, &C::SetStopOnException>("StopOnException", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Stop the application on the first unhandled callback error.", {}, Detail::PrepareApplicationFlag<&C::StopOnException_>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetShowMainForm, &C::SetShowMainForm>("ShowMainForm", nullptr, TPropertyRole::PersistentValue, nullptr,
				L"Allow Run to show a newly created main form when its Visible property is true.", {},
				Detail::PrepareApplicationFlag<&C::ShowMainForm_>)
				.WithCategory(TPropertyCategory::Behavior) },
		{}, TClassConstruction::Concrete,
		{ { "HintPause", std::int64_t{ 500 } }, { "HintHidePause", std::int64_t{ 2500 } }, { "HintShortPause", std::int64_t{ 0 } },
			{ "HintShortCuts", true }, { "Title", std::wstring{} }, { "StopOnException", false }, { "ShowMainForm", true },
			{ "HelpDatabase", TComponentRef<TComponent>{} } },
		{}, {}, Detail::ValidateApplicationPropertiesOwner);
	return Type;
}

const TClassIdentity& TApplicationProperties::GetClassIdentity() const
{
	return StaticIdentity();
}
