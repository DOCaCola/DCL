struct TTaskbar::TWrite final : TPreparedPropertyWrite
{
	enum class TField
	{
		Range,
		State,
		Icon,
		Hint
	};

	Detail::TPropertyReceiver<TTaskbar> Target;
	TField Field;
	TPropertyValue Next;
	std::int64_t Position = 0;

	TWrite(TTaskbar& Bar, TField Key, std::span<const TPropertyValue> Values)
		: Target(Bar)
		, Field(Key)
		, Next(Values[0])
	{
		if (Field == TField::Range)
			Position = std::get<std::int64_t>(Values[1]);
	}

	template<TField Key>
	static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TWrite>(Detail::DescriptorReceiver<TTaskbar>(C), Key, V);
	}

	bool IsCurrent() const override
	{
		return Target.Model() != nullptr;
	}

	void Publish() noexcept override
	{
		auto& S = *Target.Model()->State_;
		switch (Field)
		{
			case TField::Range:
				S.Maximum = std::get<std::int64_t>(Next);
				S.Value = Position;
				break;
			case TField::State:
				S.State = static_cast<TTaskbarProgressState>(std::get<std::int64_t>(Next));
				break;
			case TField::Icon:
				S.Icon = std::get<TImageCollection>(Next);
				break;
			case TField::Hint:
				S.Hint.swap(std::get<std::wstring>(Next));
				break;
		}
	}

	void Complete() override
	{
		if (auto* Bar = Target.Get())
		{
			auto& S = *Bar->State_;
			if (Field == TField::Range || Field == TField::State)
				S.Progress();
			else if (Field == TField::Icon || S.Icon.GetCount())
				S.Overlay();
		}
	}
};

const TClassDescriptor& TTaskbar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TTaskbar;
		using F = TWrite::TField;
		constexpr auto P = TPropertyRole::PersistentValue;
		const auto Receiver = +[](TComponent& Object)
		{
			(void)Detail::DescriptorReceiver<C>(Object);
		};
		const TPropertyChoice States[]{ { std::int64_t{ 0 }, L"None" }, { std::int64_t{ 1 }, L"Indeterminate" }, { std::int64_t{ 2 }, L"Normal" },
			{ std::int64_t{ 3 }, L"Error" }, { std::int64_t{ 4 }, L"Paused" } };
		const auto Nonnegative = +[](const TPropertyValue& V)
		{
			if (std::get<std::int64_t>(V) < 0)
				throw std::invalid_argument("Taskbar progress must be nonnegative.");
		};
		constexpr std::string_view Members[]{ "ProgressMaxValue", "ProgressValue" };
		TPropertyGroupDescriptor Range(
			"TaskbarRange", Members,
			[](std::span<const TPropertyValue> V)
			{
				if (std::get<std::int64_t>(V[1]) > std::get<std::int64_t>(V[0]))
					throw std::invalid_argument("Taskbar progress exceeds its maximum.");
			},
			[](TComponent& Object, std::span<const TPropertyValue> V)
			{
				Detail::DescriptorReceiver<C>(Object).SetProgressRange(std::get<std::int64_t>(V[0]), std::get<std::int64_t>(V[1]));
			},
			Receiver,
			[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view>)
			{
				auto& Value = std::get<std::int64_t>(V[1]);
				Value = std::min(Value, std::get<std::int64_t>(V[0]));
			},
			TPropertyGroupLoadPhase::Ordinary, TWrite::Prepare<F::Range>);
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(),
			{ TPropertyDescriptor(
				  "ProgressState", TValueKind::Integer,
				  [](const TComponent& Object) -> TPropertyValue
				  {
					  return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(Object).GetProgressState());
				  },
				  [](TComponent& Object, const TPropertyValue& V)
				  {
					  Detail::DescriptorReceiver<C>(Object).SetProgressState(static_cast<TTaskbarProgressState>(std::get<std::int64_t>(V)));
				  },
				  nullptr, P,
				  [](const TPropertyValue& V)
				  {
					  Detail::CheckTaskbarState(std::get<std::int64_t>(V));
				  },
				  nullptr, Receiver, L"Progress display on the form's taskbar button.", States, TReferenceLoadPhase::References, nullptr,
				  TWrite::Prepare<F::State>)
					.WithCategory(TPropertyCategory::Appearance),
				MakeProperty<C, std::int64_t, &C::GetProgressMaxValue, &C::SetProgressMaxValue>(
					"ProgressMaxValue", nullptr, P, Nonnegative, L"Total work for determinate progress.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, std::int64_t, &C::GetProgressValue, &C::SetProgressValue>(
					"ProgressValue", nullptr, P, Nonnegative, L"Completed work, from zero to ProgressMaxValue.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeProperty<C, TImageCollection, &C::GetOverlayIcon, &C::SetOverlayIcon>(
					"OverlayIcon", nullptr, P,
					[](const TPropertyValue& V)
					{
						Detail::ValidateSingleIcon(std::get<TImageCollection>(V));
					},
					L"Small status icon over the form's taskbar button.", {}, TWrite::Prepare<F::Icon>)
					.WithCategory(TPropertyCategory::Appearance)
					.WithWireFormat(TPropertyWireFormat::SingleImage)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture)),
				MakeProperty<C, std::wstring, &C::GetOverlayHint, &C::SetOverlayHint>(
					"OverlayHint", nullptr, P,
					[](const TPropertyValue& V)
					{
						Detail::CheckOverlayHint(std::get<std::wstring>(V));
					},
					L"Accessible description of the overlay icon.", {}, TWrite::Prepare<F::Hint>)
					.WithCategory(TPropertyCategory::Accessibility) },
			{}, TClassConstruction::Concrete,
			{ { "ProgressState", std::int64_t{ 0 } }, { "ProgressMaxValue", std::int64_t{ 0 } }, { "ProgressValue", std::int64_t{ 0 } },
				{ "OverlayIcon", TImageCollection{} }, { "OverlayHint", std::wstring{} } },
			{ Range }, {},
			[](const TClassDescriptor& Owner)
			{
				if (!Owner.IsA(TForm::StaticIdentity()))
					throw std::invalid_argument("Taskbar requires a form owner.");
			});
	}();
	return Type;
}
