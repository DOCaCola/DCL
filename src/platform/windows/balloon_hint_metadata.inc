struct TBalloonHint::TWrite final : TPreparedPropertyWrite
{
	enum class TField
	{
		Delay,
		HideAfter,
		Style,
		Images
	};
	TComponentRef<TBalloonHint> Self;
	TField Field;
	std::int64_t Number = 0;
	TComponentRef<TImageList> Images, Before;
	Detail::TImageMembershipWrite Membership;

	TWrite(TBalloonHint& Hint, TField Key, const TPropertyValue& Value)
		: Self(Hint)
		, Field(Key)
	{
		if (Field != TField::Images)
		{
			Number = std::get<std::int64_t>(Value);
			return;
		}
		Images = Detail::StoredReferenceValue<TImageList>(Value);
		Before = Hint.GetImages();
		Detail::ValidateHintImages(Hint, Images);
		Membership.Bind(std::weak_ptr<Detail::TImageSubscriber>(Hint.State_), std::array{ Before }, std::array{ Images });
	}

	template<TField Key>
	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(Detail::DescriptorReceiver<TBalloonHint>(C), Key, V.front());
	}

	bool IsCurrent() const override
	{
		return Self &&
			(Field != TField::Images ||
				((!Images.GetIdentity() || Images) && Self.Get()->GetImages().GetIdentity() == Before.GetIdentity() && Membership.Current()));
	}

	void Publish() noexcept override
	{
		auto& Hint = *Self.Get()->State_;
		switch (Field)
		{
			case TField::Delay:
				Hint.Delay = static_cast<std::uint32_t>(Number);
				break;
			case TField::HideAfter:
				Hint.HideAfter = static_cast<int>(Number);
				break;
			case TField::Style:
				Hint.Style = static_cast<TBalloonHintStyle>(Number);
				break;
			case TField::Images:
				Membership.Publish();
				Hint.Images = Images;
				if (Before.GetIdentity() != Images.GetIdentity())
					Hint.ImageIndex = -1;
				break;
		}
	}

	void Complete() override
	{
		if (Self && (Field == TField::Style || Field == TField::Images))
			Detail::RefreshHintImage(*Self.Get()->State_);
	}
};

const TClassIdentity& TBalloonHint::StaticIdentity()
{
	static const TClassIdentity Identity("TBalloonHint", &TComponent::StaticIdentity());
	return Identity;
}

const TClassDescriptor& TBalloonHint::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using F = TWrite::TField;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TBalloonHint>(C);
		};
		const TPropertyChoice Choices[]{ { std::int64_t{ 0 }, L"Standard" }, { std::int64_t{ 1 }, L"Balloon" } };
		const std::array Properties{ MakeProperty<TBalloonHint, std::int64_t, &TBalloonHint::GetDelay, &TBalloonHint::SetDelay>("Delay", nullptr, P,
										 nullptr, L"Milliseconds before a requested hint appears.", {}, TWrite::Prepare<F::Delay>)
										 .WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TBalloonHint, std::int64_t, &TBalloonHint::GetHideAfter, &TBalloonHint::SetHideAfter>(
				"HideAfter", nullptr, P,
				[](const TPropertyValue& V)
				{
					if (std::get<std::int64_t>(V) < -1)
						throw std::out_of_range("Invalid hint expiry.");
				},
				L"Milliseconds from display to dismissal. Minus one keeps the hint open.", {}, TWrite::Prepare<F::HideAfter>)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"Style", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TBalloonHint>(C).GetStyle());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TBalloonHint>(C).SetStyle(static_cast<TBalloonHintStyle>(std::get<std::int64_t>(V)));
				},
				nullptr, P,
				[](const TPropertyValue& V)
				{
					const auto N = std::get<std::int64_t>(V);
					if (N < 0 || N > 1)
						throw std::invalid_argument("Invalid hint style.");
				},
				nullptr, Receiver, L"Shape of the hint window.", Choices, TReferenceLoadPhase::References, nullptr, TWrite::Prepare<F::Style>)
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"Images", TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>(Detail::DescriptorReceiver<TBalloonHint>(C).GetImages());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TBalloonHint>(C).SetImages(Detail::StoredReferenceValue<TImageList>(V));
				},
				&TImageList::StaticIdentity(), P, nullptr, nullptr, Receiver, L"Image source for explicit hint requests.", {},
				TReferenceLoadPhase::References, nullptr, TWrite::Prepare<F::Images>, {}, TReferenceDeletion::Clear)
				.WithCategory(TPropertyCategory::Appearance) };
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(), { Properties.begin(), Properties.end() }, {},
			TClassConstruction::Concrete,
			{ { "Delay", std::int64_t{ 500 } }, { "HideAfter", std::int64_t{ -1 } }, { "Style", std::int64_t{ 1 } },
				{ "Images", TComponentRef<TComponent>{} } });
	}();
	return Type;
}

const TClassIdentity& TBalloonHint::GetClassIdentity() const
{
	return StaticIdentity();
}
