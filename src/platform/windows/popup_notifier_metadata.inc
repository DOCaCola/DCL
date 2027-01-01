template<auto Member>
struct TPopupNotifier::TWrite final : TPreparedPropertyWrite
{
	using TValue = std::remove_cvref_t<decltype(std::declval<Detail::TPopupNotifierState&>().*Member)>;
	TComponentRef<TPopupNotifier> Target;
	TValue Next;

	TWrite(TPopupNotifier& C, const TValue& Value)
		: Target(C)
		, Next(Value)
	{
	}

	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TWrite>(Detail::DescriptorReceiver<TPopupNotifier>(C), std::get<TValue>(Values.front()));
	}

	bool IsCurrent() const override
	{
		return Target.Get() != nullptr;
	}

	void Publish() noexcept override
	{
		std::swap(Target.Get()->State_.get()->*Member, Next);
	}

	void Complete() override
	{
		if (auto* C = Target.Get())
		{
			if (!C->State_->Visible)
				C->State_->Position.reset();
			C->State_->Sync(true);
		}
	}
};

bool TPopupNotifier::GetVisible() const
{
	GetContext().CheckThread();
	return State_->Visible;
}

void TPopupNotifier::SetVisible(bool Value)
{
	CheckMutable();
	if (State_->Visible == Value)
		return;
	State_->Visible = Value;
	if (!Value)
		State_->Position.reset();
	State_->Sync(true);
}

std::wstring TPopupNotifier::GetTitle() const
{
	GetContext().CheckThread();
	return State_->Title;
}

void TPopupNotifier::SetTitle(const std::wstring& Value)
{
	CheckMutable();
	TControl::ValidateCaption(Value);
	if (State_->Title == Value)
		return;
	State_->Title = Value;
	State_->Sync(true);
}

std::wstring TPopupNotifier::GetText() const
{
	GetContext().CheckThread();
	return State_->Text;
}

void TPopupNotifier::SetText(const std::wstring& Value)
{
	CheckMutable();
	TControl::ValidateCaption(Value);
	if (State_->Text == Value)
		return;
	State_->Text = Value;
	State_->Sync(true);
}

TImageCollection TPopupNotifier::GetIcon() const
{
	GetContext().CheckThread();
	return State_->Icon;
}

void TPopupNotifier::SetIcon(const TImageCollection& Value)
{
	CheckMutable();
	Detail::ValidateSingleIcon(Value);
	if (State_->Icon == Value)
		return;
	State_->Icon = Value;
	State_->Sync(true);
}

TColorValue TPopupNotifier::GetColor() const
{
	GetContext().CheckThread();
	return State_->Color;
}

void TPopupNotifier::SetColor(const TColorValue& Value)
{
	CheckMutable();
	Detail::ValidateColorValue(Value);
	if (State_->Color == Value)
		return;
	State_->Color = Value;
	State_->Sync(true);
}

TFontValue TPopupNotifier::GetTextFont() const
{
	GetContext().CheckThread();
	return State_->TextFont;
}

void TPopupNotifier::SetTextFont(const TFontValue& Value)
{
	CheckMutable();
	Detail::ValidateFontValue(Value);
	if (State_->TextFont == Value)
		return;
	State_->TextFont = Value;
	State_->Sync(true);
}

TFontValue TPopupNotifier::GetTitleFont() const
{
	GetContext().CheckThread();
	return State_->TitleFont;
}

void TPopupNotifier::SetTitleFont(const TFontValue& Value)
{
	CheckMutable();
	Detail::ValidateFontValue(Value);
	if (State_->TitleFont == Value)
		return;
	State_->TitleFont = Value;
	State_->Sync(true);
}

const TClassIdentity& TPopupNotifier::StaticIdentity()
{
	static const TClassIdentity Type("TPopupNotifier", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			Traits.PublishesVisible = true;
			return Traits;
		}());
	return Type;
}

const TClassDescriptor& TPopupNotifier::StaticClass()
{
	using S = Detail::TPopupNotifierState;
	constexpr auto P = TPropertyRole::PersistentValue;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ MakeProperty<TPopupNotifier, bool, &TPopupNotifier::GetVisible, &TPopupNotifier::SetVisible>(
			  "Visible", nullptr, P, nullptr, L"Request presentation while the owning form is visible.", {}, TWrite<&S::Visible>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TPopupNotifier, std::wstring, &TPopupNotifier::GetTitle, &TPopupNotifier::SetTitle>(
				"Title", nullptr, P,
				[](const TPropertyValue& V)
				{
					TControl::ValidateCaption(std::get<std::wstring>(V));
				},
				L"Heading shown above the notification text.", {}, TWrite<&S::Title>::Prepare)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TPopupNotifier, std::wstring, &TPopupNotifier::GetText, &TPopupNotifier::SetText>(
				"Text", nullptr, P,
				[](const TPropertyValue& V)
				{
					TControl::ValidateCaption(std::get<std::wstring>(V));
				},
				L"Message displayed in the notification.", {}, TWrite<&S::Text>::Prepare)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TPopupNotifier, TImageCollection, &TPopupNotifier::GetIcon, &TPopupNotifier::SetIcon>(
				"Icon", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::ValidateSingleIcon(std::get<TImageCollection>(V));
				},
				L"One notification image with optional size variants.", {}, TWrite<&S::Icon>::Prepare)
				.WithCategory(TPropertyCategory::Appearance)
				.WithWireFormat(TPropertyWireFormat::SingleImage)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture)),
			MakeProperty<TPopupNotifier, TColorValue, &TPopupNotifier::GetColor, &TPopupNotifier::SetColor>(
				"Color", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::ValidateColorValue(std::get<TColorValue>(V));
				},
				L"Notification background color.", {}, TWrite<&S::Color>::Prepare)
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(Detail::ContentColorPresentation(TSystemColor::InfoBackground)),
			MakeProperty<TPopupNotifier, TFontValue, &TPopupNotifier::GetTextFont, &TPopupNotifier::SetTextFont>(
				"TextFont", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::ValidateFontValue(std::get<TFontValue>(V));
				},
				L"Font used to display the notification text.", {}, TWrite<&S::TextFont>::Prepare)
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Font)),
			MakeProperty<TPopupNotifier, TFontValue, &TPopupNotifier::GetTitleFont, &TPopupNotifier::SetTitleFont>(
				"TitleFont", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::ValidateFontValue(std::get<TFontValue>(V));
				},
				L"Font used for the notification heading. The system font is shown in bold.", {}, TWrite<&S::TitleFont>::Prepare)
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(Detail::SystemHeadingFontPresentation()) },
		{ MakeEvent<TPopupNotifier, &TPopupNotifier::GetOnClose>("OnClose", L"After the user dismisses the notification.")
				.WithCategory(TPropertyCategory::Behavior) },
		TClassConstruction::Concrete,
		{ { "Visible", false }, { "Title", std::wstring{} }, { "Text", std::wstring{} }, { "Icon", TImageCollection{} },
			{ "Color", TColorValue{ TSystemColor::InfoBackground } }, { "TextFont", TFontValue{ TSystemMessageFont{} } },
			{ "TitleFont", TFontValue{ TSystemMessageFont{} } } });
	return Type;
}

const TClassIdentity& TPopupNotifier::GetClassIdentity() const
{
	return StaticIdentity();
}
