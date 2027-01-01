namespace Detail
{
	namespace
	{
		constexpr std::array<std::string_view, 5> ValueFields{ "Strings", "TitleCaptions", "KeyOptions", "DisplayOptions", "ItemProps" };
		constexpr std::array<std::wstring_view, 4> KeyNames{ L"Edit", L"Add", L"Delete", L"Unique" };
		constexpr std::array<std::wstring_view, 3> DisplayNames{ L"ColumnTitles", L"AutoColResize", L"KeyColFixed" };

		unsigned ValueFlags(const TStringList& Values, std::span<const std::wstring_view> Names)
		{
			unsigned Result = 0;
			for (const auto& S : Values.GetValues())
			{
				auto I = std::ranges::find(Names, S);
				if (I == Names.end())
					throw std::invalid_argument("Unknown value list option.");
				unsigned Bit = 1u << (I - Names.begin());
				if (Bit & Result)
					throw std::invalid_argument("Duplicate value list option.");
				Result |= Bit;
			}
			return Result;
		}

		TStringList ValueOptionNames(unsigned V, std::span<const std::wstring_view> Names)
		{
			std::vector<std::wstring_view> Items;
			for (unsigned I = 0; I < Names.size(); ++I)
				if (V & (1u << I))
					Items.push_back(Names[I]);
			return TStringList(Items);
		}
	} // namespace

	struct TValueEditorAccess
	{
		using C = TValueListEditor;

		static void Validate(std::span<const TPropertyValue> V)
		{
			auto Keys = ValueFlags(std::get<TStringList>(V[2]), KeyNames);
			if (ValueOption(Keys, TValueKeyOption::Add) && !ValueOption(Keys, TValueKeyOption::Edit))
				throw std::invalid_argument("Adding keys requires key editing.");
			CheckValueList(std::get<TStringList>(V[0]), std::get<TStringList>(V[1]), Keys, ValueFlags(std::get<TStringList>(V[3]), DisplayNames),
				std::get<TValueItemProps>(V[4]));
		}

		static void Patch(std::span<const TPropertyValue> Old, std::span<TPropertyValue> Next, std::span<const std::string_view> Fields)
		{
			if (std::ranges::find(Fields, "Strings") != Fields.end() && std::ranges::find(Fields, "ItemProps") == Fields.end())
				Next[4] = RetainKeyProperties(std::get<TStringList>(Next[0]), std::get<TValueItemProps>(Old[4]));
			if (std::ranges::find(Fields, "KeyOptions") != Fields.end())
			{
				auto K = ValueFlags(std::get<TStringList>(Next[2]), KeyNames);
				auto Before = ValueFlags(std::get<TStringList>(Old[2]), KeyNames);
				K = NormalizeKeyOptions(Before, K);
				Next[2] = ValueOptionNames(K, KeyNames);
			}
		}

		struct TWrite final : TPreparedPropertyWrite
		{
			TComponentRef<C> Target;
			TStringList BeforeStrings, BeforeTitles, Strings, Titles;
			unsigned BeforeKeys, BeforeDisplay, Keys, Display;
			TValueItemProps BeforeProps, Props;

			TWrite(C& O, std::span<const TPropertyValue> V)
				: Target(O)
				, BeforeStrings(O.Strings_)
				, BeforeTitles(O.Titles_)
				, Strings(std::get<TStringList>(V[0]))
				, Titles(std::get<TStringList>(V[1]))
				, BeforeKeys(O.Keys_)
				, BeforeDisplay(O.Display_)
				, Keys(ValueFlags(std::get<TStringList>(V[2]), KeyNames))
				, Display(ValueFlags(std::get<TStringList>(V[3]), DisplayNames))
				, BeforeProps(O.Props_)
				, Props(std::get<TValueItemProps>(V[4]))
			{
				Validate(V);
			}

			bool IsCurrent() const override
			{
				return Target && Target.Get()->Strings_ == BeforeStrings && Target.Get()->Titles_ == BeforeTitles &&
					Target.Get()->Keys_ == BeforeKeys && Target.Get()->Display_ == BeforeDisplay && Target.Get()->Props_ == BeforeProps;
			}

			void Publish() noexcept override
			{
				auto& O = *Target.Get();
				O.Strings_ = Strings;
				O.Titles_ = Titles;
				O.Keys_ = Keys;
				O.Display_ = Display;
				O.Props_ = Props;
			}

			void Complete() override
			{
				if (Target)
				{
					Target.Get()->EndEdit(false);
					Target.Get()->Project();
				}
			}
		};

		template<int I>
		static TPropertyDescriptor Property()
		{
			auto Property = TPropertyDescriptor(
				ValueFields[I], I == 4 ? TValueKind::ValueItemProps : TValueKind::Utf16StringList,
				+[](const TComponent& O) -> TPropertyValue
				{
					const auto& G = DescriptorReceiver<C>(O);
					if constexpr (I == 0)
						return G.Strings_;
					else if constexpr (I == 1)
						return G.Titles_;
					else if constexpr (I == 2)
						return ValueOptionNames(G.Keys_, KeyNames);
					else if constexpr (I == 3)
						return ValueOptionNames(G.Display_, DisplayNames);
					else
						return G.Props_;
				},
				+[](TComponent& O, const TPropertyValue& V)
				{
					auto& G = DescriptorReceiver<C>(O);
					if constexpr (I == 0)
						G.SetStrings(std::get<TStringList>(V));
					else if constexpr (I == 1)
						G.SetTitleCaptions(std::get<TStringList>(V));
					else if constexpr (I == 2)
						G.SetKeyOptions(ValueFlags(std::get<TStringList>(V), KeyNames));
					else if constexpr (I == 3)
						G.SetDisplayOptions(ValueFlags(std::get<TStringList>(V), DisplayNames));
					else
						G.SetItemProps(std::get<TValueItemProps>(V));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				}).WithCategory(TPropertyCategory::Data);
			if constexpr (I == 2 || I == 3)
				std::move(Property).WithCompiledRead("Dcl::TCompiledFormReads::" + std::string(ValueFields[I]));
			if constexpr (I == 2)
				return GridSetProperty(Property, KeyNames);
			else if constexpr (I == 3)
				return GridSetProperty(Property, DisplayNames);
			else if constexpr (I == 4)
				return Property.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::ValueItemProps));
			else
				return Property.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList));
		}
	};
} // namespace Detail

const TClassIdentity& TValueListEditor::StaticIdentity()
{
	static const TClassIdentity Id("TValueListEditor", &TDrawGrid::StaticIdentity(),
		[]
		{
			auto Traits = TDrawGrid::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 306, 300 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TValueListEditor::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TValueListEditor::StaticClass()
{
	using C = TValueListEditor;
	using A = Detail::TValueEditorAccess;
	static const TClassDescriptor Type(StaticIdentity(), &TDrawGrid::StaticClass(),
		{ A::Property<0>(), A::Property<1>(), A::Property<2>(), A::Property<3>(), A::Property<4>() },
		{ MakeEvent<C, &C::GetOnValidate>("OnValidate", L"Validate a pending key or value.").WithCategory(TPropertyCategory::Behavior),
			MakeEvent<C, &C::GetOnGetPickList>("OnGetPickList", L"Supply choices for a key.").WithCategory(TPropertyCategory::Behavior),
			MakeEvent<C, &C::GetOnEditButtonClick>("OnEditButtonClick", L"Edit a value with its ellipsis button.")
				.WithCategory(TPropertyCategory::Action) },
		TClassConstruction::Concrete,
		{ { "Strings", TStringList{} }, { "TitleCaptions", TStringList(std::array<std::wstring_view, 2>{ L"Key", L"Value" }) },
			{ "KeyOptions", TStringList{} }, { "DisplayOptions", TStringList(Detail::DisplayNames) }, { "ItemProps", TValueItemProps{} },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 306, 300 } } } },
		{ TPropertyGroupDescriptor(
			"ValueListData", Detail::ValueFields, A::Validate,
			[](TComponent& O, std::span<const TPropertyValue> V)
			{
				A::TWrite Write(Detail::DescriptorReceiver<C>(O), V);
				Write.Publish();
				Write.Complete();
			},
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			A::Patch, TPropertyGroupLoadPhase::Ordinary,
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<A::TWrite>(Detail::DescriptorReceiver<C>(O), V);
			}) },
		{}, nullptr, nullptr, nullptr, std::span(Detail::GridFields).first(9), {},
		std::array{ TPropertyGroupReplacement{ "GridData", std::nullopt } });
	return Type;
}

void TCompiledFormWrites::ValueListData(TValueListEditor& Control, const TStringList& Strings, const TStringList& TitleCaptions,
	const TStringList& KeyOptions, const TStringList& DisplayOptions, const TValueItemProps& ItemProps)
{
	using namespace Detail;
	const std::array<TPropertyValue, 5> Values{ Strings, TitleCaptions, KeyOptions, DisplayOptions, ItemProps };
	TValueEditorAccess::TWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

TStringList TCompiledFormReads::KeyOptions(const TValueListEditor& C)
{
	return Detail::ValueOptionNames(static_cast<unsigned>(C.GetKeyOptions()), Detail::KeyNames);
}

TStringList TCompiledFormReads::DisplayOptions(const TValueListEditor& C)
{
	return Detail::ValueOptionNames(static_cast<unsigned>(C.GetDisplayOptions()), Detail::DisplayNames);
}
