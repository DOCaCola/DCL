struct TTrayIcon::TWrite final : TPreparedPropertyWrite
{
	enum class TField
	{
		Visible,
		Hint,
		Icon,
		Menu,
		Title,
		Body,
		Flags,
		Icons,
		Index,
		Animate,
		Interval,
		Timeout
	};
	Detail::TPropertyReceiver<TTrayIcon> Target;
	TField Field;
	TPropertyValue Next;
	TComponentRef<TImageList> Images, Before;
	Detail::TImageMembershipWrite Membership;
	TComponentRef<TContextMenu> Menu;

	TWrite(TTrayIcon& Tray, TField Key, const TPropertyValue& Value)
		: Target(Tray)
		, Field(Key)
		, Next(Value)
	{
		if (Key == TField::Icons)
		{
			Images = Detail::StoredReferenceValue<TImageList>(Value);
			Detail::ValidateStoredReference(Tray, Images);
			Before = Tray.GetIcons();
			Membership.Bind(Target.PublishedRef(), std::array{ Before }, std::array{ Images });
		}
		if (Key == TField::Menu)
		{
			Menu = Detail::StoredReferenceValue<TContextMenu>(Next);
			Tray.ValidateContextMenu(Menu);
		}
	}

	template<TField Key>
	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(Detail::DescriptorReceiver<TTrayIcon>(C), Key, V.front());
	}

	bool IsCurrent() const override
	{
		return Target.Model() && (!Menu.GetIdentity() || Menu) && (!Images.GetIdentity() || Images) && Membership.Current();
	}

	void Publish() noexcept override
	{
		auto& S = *Target.Model()->State_;
		switch (Field)
		{
			case TField::Visible:
				S.Visible = std::get<bool>(Next);
				break;
			case TField::Hint:
				S.Hint.swap(std::get<std::wstring>(Next));
				break;
			case TField::Icon:
				S.Icon = std::get<TImageCollection>(Next);
				break;
			case TField::Menu:
				S.Menu = Menu;
				break;
			case TField::Title:
				S.BalloonTitle.swap(std::get<std::wstring>(Next));
				break;
			case TField::Body:
				S.BalloonHint.swap(std::get<std::wstring>(Next));
				break;
			case TField::Icons:
				Membership.Publish();
				S.Icons = Images;
				break;
			case TField::Index:
				S.Index = std::get<std::int64_t>(Next);
				break;
			case TField::Animate:
				S.Animate = std::get<bool>(Next);
				break;
			case TField::Interval:
				S.Interval = std::get<std::int64_t>(Next);
				break;
			case TField::Timeout:
				S.Timeout = std::get<std::int64_t>(Next);
				break;
			case TField::Flags:
				S.Flags = static_cast<TBalloonFlags>(std::get<std::int64_t>(Next));
				break;
		}
	}

	void Complete() override
	{
		auto* Tray = Target.Get();
		if (!Tray || !Tray->State_->Session)
			return;
		auto& Service = *Tray->State_->Session->TrayIcons;
		if (Field == TField::Icons || Field == TField::Interval || Field == TField::Animate)
			Service.Schedule(*Tray->State_);
		if (Field == TField::Visible)
			Service.Visibility(*Tray);
		else if (Field == TField::Icon || Field == TField::Icons || Field == TField::Index)
			Service.Changed(*Tray);
		else if (Field == TField::Hint)
		{
			if (Detail::SplitHint(Tray->State_->Hint).Short != Detail::SplitHint(std::get<std::wstring>(Next)).Short)
				Service.Changed(*Tray, NIF_TIP | NIF_SHOWTIP);
		}
		else
			Service.Retry(*Tray);
	}
};

void TTrayIcon::SetIcons(TComponentRef<TImageList> Value)
{
	CheckMutable();
	TWrite Write(*this, TWrite::TField::Icons, TComponentRef<TComponent>(Value));
	Write.Publish();
	Write.Complete();
}

void TTrayIcon::SetIconIndex(std::int64_t Value)
{
	CheckMutable();
	Detail::TrayNumber(Value, 0, INT_MAX);
	if (State_->Index == Value)
		return;
	TWrite Write(*this, TWrite::TField::Index, Value);
	Write.Publish();
	Write.Complete();
}

void TTrayIcon::SetAnimate(bool Value)
{
	CheckMutable();
	if (State_->Animate == Value)
		return;
	TWrite Write(*this, TWrite::TField::Animate, Value);
	Write.Publish();
	Write.Complete();
}

void TTrayIcon::SetAnimateInterval(std::int64_t Value)
{
	CheckMutable();
	Detail::TrayNumber(Value, 0, USER_TIMER_MAXIMUM);
	if (State_->Interval == Value)
		return;
	TWrite Write(*this, TWrite::TField::Interval, Value);
	Write.Publish();
	Write.Complete();
}

void TTrayIcon::SetBalloonTimeout(std::int64_t Value)
{
	CheckMutable();
	Detail::TrayNumber(Value, 0, INT_MAX);
	if (State_->Timeout == Value)
		return;
	TWrite Write(*this, TWrite::TField::Timeout, Value);
	Write.Publish();
	Write.Complete();
}

const TClassIdentity& TTrayIcon::StaticIdentity()
{
	static const TClassIdentity Identity("TTrayIcon", &TComponent::StaticIdentity(),
		[]
		{
			auto Traits = TComponent::StaticIdentity().GetTraits();
			Traits.PublishesVisible = true;
			return Traits;
		}());
	return Identity;
}

const TClassDescriptor& TTrayIcon::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using F = TWrite::TField;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TTrayIcon>(C);
		};
		const TPropertyChoice Choices[]{ { std::int64_t{ 0 }, L"None" }, { std::int64_t{ 1 }, L"Info" }, { std::int64_t{ 2 }, L"Warning" },
			{ std::int64_t{ 3 }, L"Error" } };
		const std::array Properties{ TPropertyDescriptor(
										 "Icons", TValueKind::ComponentReference,
										 [](const TComponent& C) -> TPropertyValue
										 {
											 return TComponentRef<TComponent>(Detail::DescriptorReceiver<TTrayIcon>(C).GetIcons());
										 },
										 [](TComponent& C, const TPropertyValue& V)
										 {
											 TWrite Write(Detail::DescriptorReceiver<TTrayIcon>(C), F::Icons, V);
											 Write.Publish();
											 Write.Complete();
										 },
										 &TImageList::StaticIdentity(), P, nullptr, nullptr, Receiver, L"Source of tray icon frames.", {},
										 TReferenceLoadPhase::References, nullptr, TWrite::Prepare<F::Icons>, {}, TReferenceDeletion::Clear)
										 .WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TTrayIcon, std::int64_t, &TTrayIcon::GetIconIndex, &TTrayIcon::SetIconIndex>(
				"IconIndex", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::TrayNumber(std::get<std::int64_t>(V), 0, INT_MAX);
				},
				L"Icon displayed from Icons.", {}, TWrite::Prepare<F::Index>)
				.WithCategory(TPropertyCategory::Appearance),
			MakeProperty<TTrayIcon, bool, &TTrayIcon::GetAnimate, &TTrayIcon::SetAnimate>(
				"Animate", nullptr, P, nullptr, L"Cycle through the assigned images while visible.", {}, TWrite::Prepare<F::Animate>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTrayIcon, std::int64_t, &TTrayIcon::GetAnimateInterval, &TTrayIcon::SetAnimateInterval>(
				"AnimateInterval", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::TrayNumber(std::get<std::int64_t>(V), 0, USER_TIMER_MAXIMUM);
				},
				L"Milliseconds between animation frames. Zero pauses animation.", {}, TWrite::Prepare<F::Interval>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTrayIcon, std::int64_t, &TTrayIcon::GetBalloonTimeout, &TTrayIcon::SetBalloonTimeout>(
				"BalloonTimeout", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::TrayNumber(std::get<std::int64_t>(V), 0, INT_MAX);
				},
				L"Requested balloon duration in milliseconds. Windows can apply its accessibility setting.", {}, TWrite::Prepare<F::Timeout>)
				.WithCategory(TPropertyCategory::Behavior),

			MakeProperty<TTrayIcon, bool, &TTrayIcon::GetVisible, &TTrayIcon::SetVisible>(
				"Visible", nullptr, P, nullptr, L"Request a notification area icon at runtime.", {}, TWrite::Prepare<F::Visible>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTrayIcon, std::wstring, &TTrayIcon::GetHint, &TTrayIcon::SetHint>(
				"Hint", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::CheckTrayText(std::get<std::wstring>(V));
				},
				L"Standard notification area tooltip.", {}, TWrite::Prepare<F::Hint>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTrayIcon, TImageCollection, &TTrayIcon::GetIcon, &TTrayIcon::SetIcon>(
				"Icon", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::ValidateSingleIcon(std::get<TImageCollection>(V));
				},
				L"One image asset with its size variants. Empty uses the application icon.", {}, TWrite::Prepare<F::Icon>)
				.WithCategory(TPropertyCategory::Appearance)
				.WithWireFormat(TPropertyWireFormat::SingleImage)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture)),
			TPropertyDescriptor(
				"ContextMenu", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TTrayIcon>(C).GetContextMenu());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TTrayIcon>(C).SetContextMenu(Detail::StoredReferenceValue<TContextMenu>(V));
				},
				&TContextMenu::StaticIdentity(), P, nullptr, nullptr, Receiver, L"Menu shown for a context request on this icon.", {},
				TReferenceLoadPhase::References, nullptr, TWrite::Prepare<F::Menu>, {}, TReferenceDeletion::Clear)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTrayIcon, std::wstring, &TTrayIcon::GetBalloonTitle, &TTrayIcon::SetBalloonTitle>(
				"BalloonTitle", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::CheckTrayText(std::get<std::wstring>(V));
				},
				L"Title for an explicit balloon request.", {}, TWrite::Prepare<F::Title>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TTrayIcon, std::wstring, &TTrayIcon::GetBalloonHint, &TTrayIcon::SetBalloonHint>(
				"BalloonHint", nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::CheckTrayText(std::get<std::wstring>(V));
				},
				L"Body for an explicit balloon request.", {}, TWrite::Prepare<F::Body>)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"BalloonFlags", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TTrayIcon>(C).GetBalloonFlags());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TTrayIcon>(C).SetBalloonFlags(static_cast<TBalloonFlags>(std::get<std::int64_t>(V)));
				},
				nullptr, P,
				[](const TPropertyValue& V)
				{
					Detail::CheckTrayFlags(std::get<std::int64_t>(V));
				},
				nullptr, Receiver, L"Shell information icon for the balloon.", Choices, TReferenceLoadPhase::References, nullptr,
				TWrite::Prepare<F::Flags>)
				.WithCategory(TPropertyCategory::Behavior) };
		const std::array Events{ MakeEvent<TTrayIcon, &TTrayIcon::GetOnMouseDown>("OnMouseDown", L"Notification area mouse input in screen pixels.")
									 .WithCategory(TPropertyCategory::Mouse),
			MakeEvent<TTrayIcon, &TTrayIcon::GetOnMouseUp>("OnMouseUp", L"Notification area mouse input in screen pixels.")
				.WithCategory(TPropertyCategory::Mouse),
			MakeEvent<TTrayIcon, &TTrayIcon::GetOnMouseMove>("OnMouseMove", L"Notification area mouse input in screen pixels.")
				.WithCategory(TPropertyCategory::Mouse),

			MakeEvent<TTrayIcon, &TTrayIcon::GetOnAnimate>("OnAnimate", L"Before a visible notification icon advances to its next frame.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TTrayIcon, &TTrayIcon::GetOnClick>("OnClick", L"When the notification icon is activated by pointer or keyboard.")
				.WithCategory(TPropertyCategory::Action),
			MakeEvent<TTrayIcon, &TTrayIcon::GetOnDblClick>("OnDblClick", L"When the notification icon is double-clicked.")
				.WithCategory(TPropertyCategory::Action),
			MakeEvent<TTrayIcon, &TTrayIcon::GetOnBalloonClick>("OnBalloonClick", L"When the user selects a balloon notification.")
				.WithCategory(TPropertyCategory::Action) };
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), { Properties.begin(), Properties.end() },
			{ Events.begin(), Events.end() }, TClassConstruction::Concrete,
			{ { "Visible", false }, { "Icons", TComponentRef<TComponent>{} }, { "IconIndex", std::int64_t{ 0 } }, { "Animate", false },
				{ "AnimateInterval", std::int64_t{ 1000 } }, { "BalloonTimeout", std::int64_t{ 10000 } }, { "Hint", std::wstring{} },
				{ "Icon", TImageCollection{} }, { "ContextMenu", TComponentRef<TComponent>{} }, { "BalloonTitle", std::wstring{} },
				{ "BalloonHint", std::wstring{} }, { "BalloonFlags", std::int64_t{ 0 } } });
	}();
	return Type;
}

const TClassIdentity& TTrayIcon::GetClassIdentity() const
{
	return StaticIdentity();
}
