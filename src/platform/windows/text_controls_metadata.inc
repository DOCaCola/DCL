namespace Detail
{
	template<auto Member>
	struct TTextControlAccess::TWrite final : TPreparedPropertyWrite
	{
		using TValue = std::remove_cvref_t<decltype(std::declval<TRichEdit>().*Member)>;
		TComponentRef<TRichEdit> Owner;
		TValue Before, After;

		static const TValue& Read(TRichEdit& C)
		{
			if constexpr (std::is_same_v<TValue, TStringList>)
				return C.GetLines();
			else
				return C.*Member;
		}

		TWrite(TRichEdit& C, TValue Value)
			: Owner(C)
			, Before(Read(C))
			, After(std::move(Value))
		{
		}

		bool IsCurrent() const override
		{
			return Owner && Read(*Owner.Get()) == Before;
		}

		void Publish() noexcept override
		{
			std::swap(Owner.Get()->*Member, After);
		}

		void Complete() override
		{
			auto* C = Owner.Get();
			if (!C)
				return;
			if constexpr (std::is_same_v<TValue, TStringList>)
			{
				C->Selection_ = {};
				C->SavedRtf_.clear();
			}
			if (!C->GetHandle())
				return;
			if constexpr (std::is_same_v<TValue, TStringList>)
				Text(*C);
			else if constexpr (std::is_same_v<TValue, TScrollBars>)
				Layout(*C);
			else if constexpr (std::is_same_v<TValue, int>)
				Limit(*C);
			else if constexpr (Member == &TRichEdit::ReadOnly_)
				SendMessageW(C->GetHandle(), EM_SETREADONLY, C->ReadOnly_, 0);
			else if constexpr (Member == &TRichEdit::DetectUrls_)
				LinkDetection(*C);
			else if constexpr (Member == &TRichEdit::PlainText_)
				Mode(*C);
			else
				Layout(*C);
		}

		static std::unique_ptr<TPreparedPropertyWrite> Prepare(
			TComponent& Component, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
		{
			auto& C = DescriptorReceiver<TRichEdit>(Component);
			if constexpr (std::is_same_v<TValue, int> || std::is_enum_v<TValue>)
				return std::make_unique<TWrite>(C, static_cast<TValue>(std::get<std::int64_t>(Values.front())));
			else
				return std::make_unique<TWrite>(C, std::get<TValue>(Values.front()));
		}
	};
} // namespace Detail

const TClassIdentity& TLinkLabel::StaticIdentity()
{
	static const TClassIdentity Id("TLinkLabel", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 140, 24 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TLinkLabel::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TLinkLabel::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TLinkLabel;
		using namespace Detail;
		const auto Props = WithLayoutProperties<63>(std::array<TPropertyDescriptor, 0>{});
		const std::array<TPropertyAssignment, 3> OwnDefaults{ { { "TabStop", true },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 140, 24 } } }, { "Caption", std::wstring(L"<a>Link</a>") } } };
		const std::array Events{ MakeEvent<C, &C::GetOnLinkClick>("OnLinkClick", L"A link was activated by mouse, keyboard or accessibility.")
				.WithCategory(TPropertyCategory::Action) };
		const auto Defaults = WithLayoutDefaults<63>(OwnDefaults);
		auto Colors = Detail::ParentBackgroundMetadata(TContentColorDefaults{});
		for (const auto& Property : Props)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			ControlInputEvents<C,
				InputClick | InputDoubleClick | InputMouseDown | InputMouseUp | InputMouseMove | InputMouseEnter | InputMouseLeave | InputEnter |
					InputExit | InputKeyDown | InputKeyUp | InputKeyPress>(Events),
			TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), {}, nullptr, nullptr, nullptr, {}, OrdinaryLayout);
	}();
	return Type;
}

const TClassIdentity& TRichEdit::StaticIdentity()
{
	static const TClassIdentity Id("TRichEdit", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 220, 100 };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseDown | Dcl::Detail::InputMouseUp |
				Dcl::Detail::InputMouseMove | Dcl::Detail::InputMouseEnter | Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter |
				Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown | Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TRichEdit::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TRichEdit::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TRichEdit;
		using namespace Detail;
		constexpr auto P = TPropertyRole::PersistentValue;
		using A = TTextControlAccess;
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Horizontal" },
			TPropertyChoice{ std::int64_t{ 2 }, L"Vertical" }, TPropertyChoice{ std::int64_t{ 3 }, L"Both" } };
		const std::array Own{
			ClientBorderProperty(+[](TComponent& C)
				{
					(void)Detail::DescriptorReceiver<TRichEdit>(C);
				}),
			MakeProperty<C, TStringList, &C::GetLines, &C::SetLines>(
				"Lines", nullptr, P,
				[](const TPropertyValue& V)
				{
					(void)JoinRichLines(std::get<TStringList>(V));
				},
				L"Plain text stored as lines.", {}, A::TWrite<&C::Lines_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
			MakeProperty<C, bool, &C::GetReadOnly, &C::SetReadOnly>(
				"ReadOnly", nullptr, P, nullptr, L"Prevent user edits.", {}, A::TWrite<&C::ReadOnly_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetWordWrap, &C::SetWordWrap>(
				"WordWrap", nullptr, P, nullptr, L"Wrap paragraphs to the editor width.", {}, A::TWrite<&C::WordWrap_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			TPropertyDescriptor(
				"ScrollBars", TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					return static_cast<std::int64_t>(DescriptorReceiver<C>(O).GetScrollBars());
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					DescriptorReceiver<C>(O).SetScrollBars(static_cast<TScrollBars>(std::get<std::int64_t>(V)));
				},
				nullptr, P, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				L"Scroll bars available in this editor.", Choices, TReferenceLoadPhase::References, nullptr, A::TWrite<&C::ScrollBars_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, std::int64_t, &C::GetMaxLength, &C::SetMaxLength>(
				"MaxLength", nullptr, P,
				[](const TPropertyValue& V)
				{
					if (std::get<std::int64_t>(V) < 0 || std::get<std::int64_t>(V) > INT_MAX)
						throw std::out_of_range("MaxLength is outside the native range.");
				},
				L"Maximum length of user input in UTF-16 units. Zero uses the native maximum.", {}, A::TWrite<&C::MaxLength_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetDetectUrls, &C::SetDetectUrls>(
				"DetectUrls", nullptr, P, nullptr, L"Identify URLs in the editor and report link clicks.", {}, A::TWrite<&C::DetectUrls_>::Prepare)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<C, bool, &C::GetPlainText, &C::SetPlainText>(
				"PlainText", nullptr, P, nullptr, L"Restrict native editing and paste to plain text.", {}, A::TWrite<&C::PlainText_>::Prepare)
				.WithCategory(TPropertyCategory::Appearance),
		};
		const auto Props = WithLayoutProperties<63>(Own);
		const std::array<TPropertyAssignment, 10> OwnDefaults{ { { "TabStop", true }, { "BorderStyle", std::int64_t{ 1 } },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 220, 100 } } }, { "Lines", TStringList{} }, { "ReadOnly", false },
			{ "WordWrap", true }, { "ScrollBars", std::int64_t{ 0 } }, { "MaxLength", std::int64_t{ 0 } }, { "PlainText", false },
			{ "DetectUrls", false } } };
		const std::array Events{ MakeEvent<C, &C::GetOnChange>("OnChange", L"The text changed.").WithCategory(TPropertyCategory::Behavior),
			MakeEvent<C, &C::GetOnLinkClick>("OnLinkClick", L"A detected link was clicked. The handler decides whether to open it.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<C, &C::GetOnSelectionChange>("OnSelectionChange", L"The native selection changed.").WithCategory(TPropertyCategory::Behavior) };
		const std::array<std::string_view, 1> Withheld{ "Caption" };
		const auto Defaults = WithLayoutDefaults<63>(OwnDefaults);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), { Props.begin(), Props.end() },
			ControlInputEvents<C,
				InputClick | InputDoubleClick | InputMouseDown | InputMouseUp | InputMouseMove | InputMouseEnter | InputMouseLeave | InputEnter |
					InputExit | InputKeyDown | InputKeyUp | InputKeyPress>(Events),
			TClassConstruction::Concrete, { Defaults.begin(), Defaults.end() }, {}, {}, nullptr, nullptr, nullptr, Withheld, OrdinaryLayout);
	}();
	return Type;
}
