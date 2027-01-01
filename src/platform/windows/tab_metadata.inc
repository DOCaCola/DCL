namespace Detail
{
	struct TTabAccess::TItemsWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TCustomTabs> Target;
		TStringList Before, After;
		int Previous, Index;

		TItemsWrite(TCustomTabs& C, std::span<const TPropertyValue> Values)
			: Target(C)
			, Before(C.Tabs_)
			, After(std::get<TStringList>(Values[0]))
			, Previous(C.Index_)
			, Index(CheckedIntegerCast<int>(std::get<std::int64_t>(Values[1])))
		{
			Validate(After, Index);
		}

		bool IsCurrent() const override
		{
			return Target.Model() && Target.Model()->Tabs_ == Before && Target.Model()->Index_ == Previous;
		}

		void Publish() noexcept override
		{
			Target.Model()->Tabs_ = After;
			Target.Model()->Index_ = Index;
		}

		void Complete() override
		{
			if (!Target)
				return;
			Project(*Target.Get());
			if (Target)
				TAccessibilityAccess::Changed(*Target.Get(),
					std::array{ TAccessibleChange{ 0, Before == After ? TAccessibleChangeKind::Selection : TAccessibleChangeKind::Structure } });
		}
	};

	struct TTabAccess::TImagesWrite final : TBoundImagesWrite<TTabControl, TTabAccess::RefreshImages>
	{
		TImagesWrite(TTabControl& Tabs, TComponentRef<TImageList> Images)
			: TBoundImagesWrite(Tabs, Tabs.Images_, Images)
		{
		}
	};

	template<class C>
	struct TTabAccess::TAppearanceWrite final : TPreparedPropertyWrite
	{
		using TStyle = decltype(std::declval<C>().GetStyle());

		struct TAppearance
		{
			TTabPosition Position;
			TStyle Style;
			bool Option;
			bool operator==(const TAppearance&) const = default;
		};

		TPropertyReceiver<C> Target;
		TAppearance Before, After;

		static TAppearance Read(C& Owner)
		{
			if constexpr (std::is_same_v<C, TTabControl>)
				return { Owner.Position_, Owner.Style_, Owner.Multiline_ };
			else
				return { Owner.Position_, Owner.Style_, Owner.SoftTop_ };
		}

		static void Check(std::span<const TPropertyValue> V)
		{
			if constexpr (std::is_same_v<C, TTabControl>)
			{
				const auto Position = std::get<std::int64_t>(V[0]);
				if (Position && std::get<std::int64_t>(V[1]))
					throw std::invalid_argument("Button tabs require the top position.");
				if (Position >= 2 && !std::get<bool>(V[2]))
					throw std::invalid_argument("Vertical tabs require multiple lines.");
			}
		}

		static void Patch(std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
		{
			const auto Edited = [&](std::string_view Key)
			{
				return std::ranges::find(Keys, Key) != Keys.end();
			};
			if constexpr (std::is_same_v<C, TTabControl>)
			{
				if (Edited("TabPosition") && !Edited("Multiline") && std::get<std::int64_t>(V[0]) >= 2)
					V[2] = true;
			}
			else
			{
				if (Edited("Style") && !Edited("SoftTop") && std::get<std::int64_t>(V[1]) == static_cast<int>(TTabSetStyle::SoftTabs))
					V[2] = true;
			}
		}

		TAppearanceWrite(C& Owner, std::span<const TPropertyValue> V)
			: Target(Owner)
			, Before(Read(Owner))
			, After{ static_cast<TTabPosition>(std::get<std::int64_t>(V[0])), static_cast<TStyle>(std::get<std::int64_t>(V[1])),
				std::get<bool>(V[2]) }
		{
			Check(V);
		}

		bool IsCurrent() const override
		{
			return Target.Model() && Read(*Target.Model()) == Before;
		}

		void Publish() noexcept override
		{
			auto& Ctl = *Target.Model();
			Ctl.Position_ = After.Position;
			Ctl.Style_ = After.Style;
			if constexpr (std::is_same_v<C, TTabControl>)
				Ctl.Multiline_ = After.Option;
			else
				Ctl.SoftTop_ = After.Option;
		}

		void Complete() override
		{
			if (Target && Target.Get()->GetHandle() && Before != After)
				Target.Get()->RecreateHandle();
		}
	};

	template<class C>
	const TClassDescriptor& TTabAccess::Descriptor()
	{
		static const TClassDescriptor Type = []
		{
			constexpr auto P = TPropertyRole::PersistentValue;
			constexpr bool Native = std::is_same_v<C, TTabControl>;
			const auto Receiver = +[](TComponent& O)
			{
				(void)DescriptorReceiver<C>(O);
			};
			std::vector<TPropertyDescriptor> Props;
			std::vector<TPropertyAssignment> Defaults;
			auto Enum = [&]<auto Member, auto Setter>(std::string_view Key, const auto& Choices)
			{
				using V = std::remove_cvref_t<decltype(std::declval<C>().*Member)>;
				Props.emplace_back(
					Key, TValueKind::Integer,
					+[](const TComponent& O) -> TPropertyValue
					{
						return static_cast<std::int64_t>(DescriptorReceiver<C>(O).*Member);
					},
					+[](TComponent& O, const TPropertyValue& Value)
					{
						(DescriptorReceiver<C>(O).*Setter)(static_cast<V>(std::get<std::int64_t>(Value)));
					},
					nullptr, P, nullptr, nullptr, Receiver, L"", Choices, TReferenceLoadPhase::References, nullptr, nullptr);
			};
			Enum.template operator()<&TCustomTabs::Position_, &C::SetTabPosition>("TabPosition",
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Top" }, TPropertyChoice{ std::int64_t{ 1 }, L"Bottom" },
					TPropertyChoice{ std::int64_t{ 2 }, L"Left" }, TPropertyChoice{ std::int64_t{ 3 }, L"Right" } });
			Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, Native ? 120 : 32 } });
			Defaults.emplace_back("TabPosition", std::int64_t{ Native ? 0 : 1 });
			Defaults.emplace_back("Style", std::int64_t{ 0 });
			std::vector<TEventDescriptor> Events{ MakeEvent<C, &C::GetOnChange>(
				"OnChange", Native ? L"After the user selects a tab." : L"Before a tab is selected. Set Allow to false to keep the current tab.")
					.WithCategory(TPropertyCategory::Behavior) };
			if constexpr (Native)
			{
				Enum.template operator()<&C::Style_, &C::SetStyle>("Style",
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Tabs" }, TPropertyChoice{ std::int64_t{ 1 }, L"Buttons" },
						TPropertyChoice{ std::int64_t{ 2 }, L"FlatButtons" } });
				Props.push_back(MakeProperty<C, bool, &C::GetMultiline, &C::SetMultiline>("Multiline", nullptr, P, nullptr, L"", {})
						.WithCategory(TPropertyCategory::Behavior));
				Props.emplace_back(
					"Images", TValueKind::ComponentReference,
					+[](const TComponent& O) -> TPropertyValue
					{
						return TComponentRef<TComponent>(DescriptorReceiver<C>(O).GetImages());
					},
					+[](TComponent& O, const TPropertyValue& V)
					{
						DescriptorReceiver<C>(O).SetImages(ButtonImageSource(V));
					},
					&TImageList::StaticIdentity(), P, nullptr, nullptr, Receiver, L"Images in tab order.", std::span<const TPropertyChoice>{},
					TReferenceLoadPhase::References, nullptr,
					+[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						return std::make_unique<TImagesWrite>(DescriptorReceiver<C>(O), ButtonImageSource(V[0]));
					},
					std::shared_ptr<const TPropertyPresentation>{}, TReferenceDeletion::Clear);
				Props.push_back(MakeProperty<C, std::int64_t, &C::GetMinTabWidth, &C::SetMinTabWidth>(
					"MinTabWidth", nullptr, P,
					[](const TPropertyValue& V)
					{
						CheckMinTabWidth(std::get<std::int64_t>(V));
					},
					L"Minimum width of each tab. Use -1 for the system default.", {},
					[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						auto& Tabs = DescriptorReceiver<C>(O);
						return std::make_unique<TPreparedStoredField<int, WidthChanged>>(
							Tabs, Tabs.MinTabWidth_, CheckedIntegerCast<int>(std::get<std::int64_t>(V.front())));
					}).WithCategory(TPropertyCategory::Layout));
				Props.push_back(MakeProperty<C, bool, &C::GetShowPaneBorder, &C::SetShowPaneBorder>("ShowPaneBorder", nullptr, P, nullptr,
					L"Draw the pane below the tab strip.", {},
					[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
					{
						auto& Tabs = DescriptorReceiver<C>(O);
						return std::make_unique<TPreparedStoredField<bool, BorderChanged>>(Tabs, Tabs.ShowPaneBorder_, std::get<bool>(V.front()));
					}).WithCategory(TPropertyCategory::Appearance));
				Defaults.emplace_back("MinTabWidth", std::int64_t{ -1 });
				Defaults.emplace_back("ShowPaneBorder", true);
				Defaults.emplace_back("Multiline", false);
				Defaults.emplace_back("Images", TComponentRef<TComponent>{});
				Events = ControlInputEvents<C, InputClick | InputDoubleClick>(Events);
				Events.push_back(
					MakeEvent<C, &C::GetOnChanging>("OnChanging", L"Before a selection change. Set Allow to false to keep the current tab.")
						.WithCategory(TPropertyCategory::Behavior));
			}
			else
			{
				Enum.template operator()<&C::Style_, &C::SetStyle>("Style",
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Standard" }, TPropertyChoice{ std::int64_t{ 1 }, L"OwnerDraw" },
						TPropertyChoice{ std::int64_t{ 2 }, L"SoftTabs" }, TPropertyChoice{ std::int64_t{ 3 }, L"ModernTabs" },
						TPropertyChoice{ std::int64_t{ 4 }, L"ModernPopout" }, TPropertyChoice{ std::int64_t{ 5 }, L"IDETabs" } });
				Props.push_back(MakeProperty<C, bool, &C::GetSoftTop, &C::SetSoftTop>("SoftTop", nullptr, P, nullptr, L"", {})
						.WithCategory(TPropertyCategory::Appearance));
				Defaults.emplace_back("SoftTop", false);
				Events.push_back(TEventDescriptor(
					"OnClick",
					[](TComponent& O) -> TEvent<>&
					{
						return DescriptorReceiver<C>(O).GetOnClick();
					},
					L"After the selected tab changes."));
			}
			const std::array<std::string_view, 3> Appearance{ "TabPosition", "Style", Native ? "Multiline" : "SoftTop" };
			return TClassDescriptor(C::StaticIdentity(), &TCustomTabs::StaticClass(), std::move(Props), std::move(Events),
				TClassConstruction::Concrete, std::move(Defaults),
				{ PreparedControlGroup<TAppearanceWrite<C>, C>("TabAppearance", Appearance, TAppearanceWrite<C>::Check, TAppearanceWrite<C>::Patch) },
				TVisualCapabilities{ true, Native, false }, nullptr, nullptr, nullptr, {}, OrdinaryLayout);
		}();
		return Type;
	}
} // namespace Detail

const TClassIdentity& TCustomTabs::StaticIdentity()
{
	static const TClassIdentity Id("TCustomTabs", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;

			return Traits;
		}());
	return Id;
}

const TClassDescriptor& TCustomTabs::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using namespace Detail;
		using C = TCustomTabs;
		constexpr auto P = TPropertyRole::PersistentValue;
		auto Props = WithLayoutProperties<63>(std::array<TPropertyDescriptor, 0>{});
		Props.push_back(MakeProperty<C, TStringList, &C::GetTabs, &C::SetTabs>("Tabs", nullptr, P)
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)));
		Props.push_back(
			MakeProperty<C, std::int64_t, &C::GetTabIndex, &C::SetTabIndex>("TabIndex", nullptr, P).WithCategory(TPropertyCategory::Behavior));
		const auto Defaults = WithLayoutDefaults<63>(std::array{ TPropertyAssignment{ "TabStop", true }, TPropertyAssignment{ "Tabs", TStringList{} },
			TPropertyAssignment{ "TabIndex", std::int64_t{ -1 } } });
		const std::array<std::string_view, 2> Members{ "Tabs", "TabIndex" };
		const std::array<std::string_view, 1> Withheld{ "Caption" };
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Props), {}, TClassConstruction::Abstract, Defaults,
			{ PreparedControlGroup<TTabAccess::TItemsWrite, C>(
				"TabSelection", Members,
				[](std::span<const TPropertyValue> V)
				{
					TTabAccess::Validate(std::get<TStringList>(V[0]), CheckedIntegerCast<int>(std::get<std::int64_t>(V[1])));
				},
				[](std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
				{
					if (std::ranges::find(Keys, "TabIndex") != Keys.end())
						return;
					const auto Count = static_cast<std::int64_t>(std::get<TStringList>(V[0]).GetCount());
					V[1] = Count ? std::clamp(std::get<std::int64_t>(V[1]), std::int64_t{ 0 }, Count - 1) : std::int64_t{ -1 };
				}) },
			{}, nullptr, nullptr, nullptr, Withheld, OrdinaryLayout);
	}();
	return Type;
}

void TTabControl::SetImages(TComponentRef<TImageList> Value)
{
	CheckMutable();
	if (Images_.GetIdentity() == Value.GetIdentity())
		return;
	Detail::TTabAccess::TImagesWrite Write(*this, Value);
	Write.Publish();
	Write.Complete();
}

const TClassIdentity& TTabControl::StaticIdentity()
{
	static const TClassIdentity Id("TTabControl", &TCustomTabs::StaticIdentity(),
		[]
		{
			auto Traits = TCustomTabs::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, true, false, false, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 120 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TTabControl::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TTabControl::StaticClass()
{
	return Detail::TTabAccess::Descriptor<TTabControl>();
}

const TClassIdentity& TTabSet::StaticIdentity()
{
	static const TClassIdentity Id("TTabSet", &TCustomTabs::StaticIdentity(),
		[]
		{
			auto Traits = TCustomTabs::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 200, 32 };
			Traits.InputEvents |= Dcl::Detail::InputClick;

			return Traits;
		}());
	return Id;
}

const TClassIdentity& TTabSet::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TTabSet::StaticClass()
{
	return Detail::TTabAccess::Descriptor<TTabSet>();
}

TDockTabSet::TDockTabSet(TConstructionKey Key)
	: TTabSet(Key)
{
	SetDockSite(true);
}

const TClassIdentity& TDockTabSet::StaticIdentity()
{
	static const TClassIdentity Id("TDockTabSet", &TTabSet::StaticIdentity());
	return Id;
}

const TClassIdentity& TDockTabSet::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TDockTabSet::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TTabSet::StaticClass(), {}, {}, TClassConstruction::Concrete, { { "DockSite", true } });
	return Type;
}

void TCompiledFormWrites::TabAppearance(TTabControl& Control, std::int64_t TabPosition, std::int64_t Style, bool Multiline)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ TabPosition, Style, Multiline };
	TTabAccess::TAppearanceWrite<TTabControl> Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::TabSelection(TCustomTabs& Control, const TStringList& Tabs, std::int64_t TabIndex)
{
	using namespace Detail;
	const std::array<TPropertyValue, 2> Values{ Tabs, TabIndex };
	TTabAccess::TItemsWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::TabAppearance(TTabSet& Control, std::int64_t TabPosition, std::int64_t Style, bool SoftTop)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ TabPosition, Style, SoftTop };
	TTabAccess::TAppearanceWrite<TTabSet> Write(Control, Values);
	Write.Publish();
	Write.Complete();
}
