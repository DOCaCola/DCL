namespace Detail
{
	template<int Min, int Max>
	void ModernInteger(const TPropertyValue& Value)
	{
		const auto N = std::get<std::int64_t>(Value);
		if (N < Min || N > Max)
			throw std::out_of_range("Control dimension or interval is outside its range.");
	}

	void ValidateSwitchCaptions(const TPropertyValue& Value)
	{
		if (std::get<TStringList>(Value).GetCount() != 2)
			throw std::invalid_argument("StateCaptions requires off and on captions.");
	}

	struct TModernControlAccess
	{
		template<class C, auto Field, auto Setter>
		static TPropertyDescriptor WeekStartProperty(std::string_view Name)
		{
			return Property<C, Field, Setter>(Name, L"Weekday in the first column.", Detail::ModernInteger<1, 7>,
				std::array{ TPropertyChoice{ std::int64_t{ 7 }, L"Sunday" }, TPropertyChoice{ std::int64_t{ 1 }, L"Monday" },
					TPropertyChoice{ std::int64_t{ 2 }, L"Tuesday" }, TPropertyChoice{ std::int64_t{ 3 }, L"Wednesday" },
					TPropertyChoice{ std::int64_t{ 4 }, L"Thursday" }, TPropertyChoice{ std::int64_t{ 5 }, L"Friday" },
					TPropertyChoice{ std::int64_t{ 6 }, L"Saturday" } });
		}

		template<class V>
		static TPropertyValue Encode(const V& Value)
		{
			if constexpr (std::is_enum_v<V> || std::is_same_v<V, int>)
				return static_cast<std::int64_t>(Value);
			else
				return Value;
		}

		template<class V>
		static V Decode(const TPropertyValue& Value)
		{
			if constexpr (std::is_enum_v<V> || std::is_same_v<V, int>)
				return static_cast<V>(CheckedIntegerCast<int>(std::get<std::int64_t>(Value)));
			else
				return std::get<V>(Value);
		}

		template<class C, auto Field>
		struct TWrite final : TPreparedPropertyWrite
		{
			using V = std::remove_cvref_t<decltype(std::declval<C&>().*Field)>;
			TComponentRef<C> Owner;
			V Before, After;

			TWrite(C& Component, const TPropertyValue& Value)
				: Owner(Component)
				, Before(Component.*Field)
				, After(Decode<V>(Value))
			{
			}

			bool IsCurrent() const override
			{
				return Owner && Owner.Get()->*Field == Before;
			}

			void Publish() noexcept override
			{
				using std::swap;
				swap(Owner.Get()->*Field, After);
			}

			void Complete() override
			{
				if (Owner)
					Owner.Get()->Refresh();
			}
		};

		template<class C, auto Field, auto Setter>
		static TPropertyDescriptor Property(
			std::string_view Name, std::wstring_view Description, TPropertyDescriptor::TValidator Validate, std::span<const TPropertyChoice> Choices)
		{
			using W = TWrite<C, Field>;
			using V = typename W::V;
			constexpr auto Kind = std::is_same_v<V, TFontValue> ? TValueKind::Font
				: std::is_same_v<V, TImageCollection>           ? TValueKind::ImageCollection
				: std::is_same_v<V, TColorValue>                ? TValueKind::Color
				: std::is_same_v<V, TStringList>                ? TValueKind::Utf16StringList
				: std::is_same_v<V, std::wstring>               ? TValueKind::Utf16String
				: std::is_same_v<V, bool>                       ? TValueKind::Boolean
																: TValueKind::Integer;
			TPropertyDescriptor Prop(
				Name, Kind,
				[](const TComponent& O)
				{
					return Encode(DescriptorReceiver<C>(O).*Field);
				},
				[](TComponent& O, const TPropertyValue& Value)
				{
					(DescriptorReceiver<C>(O).*Setter)(Decode<V>(Value));
				},
				nullptr, TPropertyRole::PersistentValue, Validate, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				Description, Choices, TReferenceLoadPhase::References, nullptr,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<W>(DescriptorReceiver<C>(O), Values.front());
				});
			if constexpr (Kind == TValueKind::Font)
				return Prop.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Font));
			else if constexpr (Kind == TValueKind::ImageCollection)
				return Prop.WithWireFormat(TPropertyWireFormat::SingleImage)
					.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Picture));
			else if constexpr (Kind == TValueKind::Color)
				return Prop.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Color));
			else if constexpr (Kind == TValueKind::Utf16StringList)
				return Prop.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList));
			else
				return Prop;
		}
	};
} // namespace Detail
