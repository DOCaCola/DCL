const TClassIdentity& TCard::StaticIdentity()
{
	static const TClassIdentity Id("TCard", &TPage::StaticIdentity());
	return Id;
}

const TClassDescriptor& TCard::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TPage::StaticClass(),
		{ MakeProperty<TCard, bool, &TCard::GetCardVisible, &TCard::SetCardVisible>("CardVisible", nullptr, TPropertyRole::PersistentValue, nullptr,
			L"Include this card in forward and backward navigation.", {},
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Card = Detail::DescriptorReceiver<TCard>(O);
				return std::make_unique<Detail::TPreparedStoredField<bool, VisibilityChanged>>(Card, Card.CardVisible_, std::get<bool>(V.front()));
			}).WithCategory(TPropertyCategory::Behavior) },
		{}, TClassConstruction::Concrete, { { "CardVisible", true } });
	return Type;
}

const TClassIdentity& TCard::GetClassIdentity() const
{
	return StaticIdentity();
}

bool TCard::GetCardVisible() const
{
	GetContext().CheckThread();
	return CardVisible_;
}

void TCard::SetCardVisible(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (CardVisible_ == Value)
		return;
	CardVisible_ = Value;
	VisibilityChanged(*this);
}

void TCard::VisibilityChanged(TComponent& Owner)
{
	auto& Card = static_cast<TCard&>(Owner);
	if (!Card.IsApplicationReady() || Card.CardVisible_)
		return;
	auto* Panel = static_cast<TCardPanel*>(Card.GetPageControl().Get());
	if (Panel && Panel->GetActiveCard().Get() == &Card)
		Panel->NextCard();
}

TCardPanel::TCardPanel(TConstructionKey Key)
	: TNotebook(Key)
	, OnCardChange_(*this)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 300, 200 });
}

const TClassIdentity& TCardPanel::StaticIdentity()
{
	static const TClassIdentity Id("TCardPanel", &TNotebook::StaticIdentity(),
		[]
		{
			auto Traits = TNotebook::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 300, 200 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TCardPanel::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TCardPanel::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCardPanel;
		auto Active = TPropertyDescriptor(
			"ActiveCard", TValueKind::ComponentReference,
			[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetConfiguredActivePage());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				const auto& Ref = std::get<TComponentRef<TComponent>>(V);
				auto Card = Ref ? TComponentRef<TCard>(Detail::DescriptorReceiver<TCard>(*Ref.Get())) : TComponentRef<TCard>{};
				Detail::DescriptorReceiver<C>(O).SetActiveCard(Card);
			},
			&TCard::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Card displayed when the panel opens.", {}, TReferenceLoadPhase::References, nullptr, Detail::TCollectionAccess::PrepareActivePage, {},
			TReferenceDeletion::Clear)
						  .WithCompiledRead("GetConfiguredActivePage");
		const auto Loop = MakeProperty<C, bool, &C::GetLoop, &C::SetLoop>("Loop", nullptr, TPropertyRole::PersistentValue, nullptr,
			L"Wrap navigation at the first and last cards.", {}, Detail::TPanelWrite<C, &C::Loop_>::Prepare)
							  .WithCategory(TPropertyCategory::Behavior);
		return TClassDescriptor(StaticIdentity(), &TNotebook::StaticClass(), { Active, Loop },
			{ MakeEvent<C, &C::GetOnCardChange>("OnCardChange", L"After the active card changes.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete,
			{ { "ActiveCard", TComponentRef<TComponent>{} }, { "Loop", true },
				{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 300, 200 } } } },
			{}, {}, nullptr, nullptr, nullptr, std::array<std::string_view, 2>{ "ActivePage", "PageIndex" });
	}();
	return Type;
}

TCard& TCardPanel::AddPage(std::wstring_view Caption)
{
	auto Pending = MakeComponent<TCard>(GetConstructionContext());
	Pending->SetCaption(Caption);
	return Adopt(std::move(Pending));
}

TComponentRef<TCard> TCardPanel::GetActiveCard() const
{
	const auto Page = GetActivePage();
	return Page ? TComponentRef<TCard>(static_cast<TCard&>(*Page.Get())) : TComponentRef<TCard>{};
}

void TCardPanel::SetActiveCard(TComponentRef<TCard> Card)
{
	SetConfiguredActivePage(Card);
}

bool TCardPanel::GetLoop() const
{
	GetContext().CheckThread();
	return Loop_;
}

void TCardPanel::SetLoop(bool Value)
{
	CheckMutable();
	Loop_ = Value;
}

void TCardPanel::ActivePageChanged(TComponentRef<TTabSheet> Previous, TComponentRef<TTabSheet> Next)
{
	if (Previous.GetIdentity() == Next.GetIdentity() || GetMode() != TCreationMode::Runtime || !IsApplicationReady() ||
		GetActiveCard().Get() != Next.Get())
		return;
	const auto Card = [](TComponentRef<TTabSheet> Page)
	{
		return Page ? TComponentRef<TCard>(static_cast<TCard&>(*Page.Get())) : TComponentRef<TCard>{};
	};
	const TCardChangeArgs Args{ Card(Previous), Card(Next) };
	Detail::ApplicationCallback(
		[&]
		{
			GetOnCardChange().Invoke(Args);
		});
}

void TCardPanel::Navigate(int Direction)
{
	CheckMutable();
	const int Count = Detail::CheckedIntegerCast<int>(GetPageCount());
	if (!Count)
		return;
	const auto Start = GetPageIndex();
	int Index = Start < 0 && Direction < 0 ? Count : Start;
	for (int Step = 0; Step < Count; ++Step)
	{
		Index += Direction;
		if (Index < 0 || Index >= Count)
		{
			if (!Loop_)
				break;
			Index = Direction > 0 ? 0 : Count - 1;
		}
		if (Index == Start)
			break;
		if (GetMode() == TCreationMode::Design || GetCard(Index).GetCardVisible())
		{
			SetPageIndex(Index);
			return;
		}
	}
	if (Start >= 0 && !GetCard(Start).GetCardVisible() && GetMode() == TCreationMode::Runtime)
	{
		TDispatchScope Scope(GetContext());
		Detail::TCollectionAccess::SwitchPage(*this, {}, false, TComponentRef<TTabSheet>{});
	}
}

void TCardPanel::NextCard()
{
	Navigate(1);
}

void TCardPanel::PreviousCard()
{
	Navigate(-1);
}
