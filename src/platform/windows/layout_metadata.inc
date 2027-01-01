namespace Detail
{
	static_assert(LayoutClientAlignment == static_cast<std::int64_t>(TAlign::Client));
	constexpr TLayoutCapabilities OrdinaryLayout{ 63, true, true, true }, ComboLayout{ 7, true, true, false }, RootLayout{ 0, false, true, true },
		SplitterLayout{ 30, true, true, true };

	void ValidateLayoutOrder(const TPropertyValue& Value)
	{
		const auto N = std::get<std::int64_t>(Value);
		if (N < INT_MIN || N > INT_MAX)
			throw std::out_of_range("Layout order exceeds native range.");
	}

	void ValidateLayoutMinimum(const TPropertyValue& Value)
	{
		const auto N = std::get<std::int64_t>(Value);
		if (N < 0 || N > INT_MAX)
			throw std::out_of_range("Layout minimum exceeds native range.");
	}

	template<unsigned Mask>
	TPropertyDescriptor LayoutAlignProperty()
	{
		const auto Choices = []
		{
			std::vector<TPropertyChoice> Values;
			constexpr std::array<const wchar_t*, 6> Names{ L"None", L"Top", L"Bottom", L"Left", L"Right", L"Client" };
			for (unsigned I = 0; I < 6; ++I)
				if (Mask & (1U << I))
					Values.push_back({ static_cast<std::int64_t>(I), Names[I] });
			return Values;
		}();
		return TPropertyDescriptor(
			"Align", TValueKind::Integer,
			[](const TComponent& C) -> TPropertyValue
			{
				return static_cast<std::int64_t>(DescriptorReceiver<TControl>(C).GetAlign());
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				DescriptorReceiver<TControl>(C).SetAlign(static_cast<TAlign>(std::get<std::int64_t>(V)));
			},
			nullptr, TPropertyRole::PersistentValue,
			[](const TPropertyValue& V)
			{
				const auto N = std::get<std::int64_t>(V);
				if (N < 0 || N > 5 || !(Mask & (1U << N)))
					throw std::invalid_argument("Alignment is not supported by this class.");
			},
			nullptr,
			[](TComponent& C)
			{
				(void)DescriptorReceiver<TControl>(C);
			},
			L"Parent layout uses configured thickness and minima; None retains configured placement.", Choices, TReferenceLoadPhase::References,
			nullptr, PrepareControlAlign)
			.WithCategory(TPropertyCategory::Layout);
	}

	std::array<TPropertyDescriptor, 2> LayoutMinimumProperties()
	{
		return { MakeProperty<TControl, std::int64_t, &TControl::GetMinWidth, &TControl::SetMinWidth>("MinWidth", nullptr,
					 TPropertyRole::PersistentValue, ValidateLayoutMinimum, L"Configured outer minimum width; aligned descendants can require more.",
					 {}, PrepareControlMinWidth)
					 .WithCategory(TPropertyCategory::Layout),
			MakeProperty<TControl, std::int64_t, &TControl::GetMinHeight, &TControl::SetMinHeight>("MinHeight", nullptr,
				TPropertyRole::PersistentValue, ValidateLayoutMinimum,
				L"Configured outer minimum height; native bars retain their measured lower bound.", {}, PrepareControlMinHeight)
				.WithCategory(TPropertyCategory::Layout) };
	}

	template<unsigned Mask, bool MinHeight = true, std::size_t N>
	auto WithLayoutProperties(const std::array<TPropertyDescriptor, N>& Own)
	{
		std::vector<TPropertyDescriptor> Result(Own.begin(), Own.end());
		if constexpr (Mask != 0)
		{
			Result.push_back(LayoutAlignProperty<Mask>());
			Result.push_back(MakeProperty<TControl, std::int64_t, &TControl::GetLayoutOrder, &TControl::SetLayoutOrder>("LayoutOrder", nullptr,
				TPropertyRole::PersistentValue, ValidateLayoutOrder, L"Order within an alignment edge; equal values follow sibling visual order.", {},
				PrepareControlLayoutOrder)
					.WithCategory(TPropertyCategory::Layout));
		}
		const auto Minima = LayoutMinimumProperties();
		Result.push_back(Minima[0]);
		if constexpr (MinHeight)
			Result.push_back(Minima[1]);
		return Result;
	}

	template<unsigned Mask, bool MinHeight = true, std::size_t N>
	auto WithLayoutDefaults(const std::array<TPropertyAssignment, N>& Own, TAlign Align = TAlign::None, int WidthMinimum = 0, int HeightMinimum = 0)
	{
		std::vector<TPropertyAssignment> Result(Own.begin(), Own.end());
		if constexpr (Mask != 0)
		{
			Result.emplace_back("Align", static_cast<std::int64_t>(Align));
			Result.emplace_back("LayoutOrder", std::int64_t{ 0 });
		}
		Result.emplace_back("MinWidth", static_cast<std::int64_t>(WidthMinimum));
		if constexpr (MinHeight)
			Result.emplace_back("MinHeight", static_cast<std::int64_t>(HeightMinimum));
		return Result;
	}
}
