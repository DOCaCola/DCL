namespace Detail
{
	struct TDdeWrite
	{
		using C = TDdeClientConv;

		struct TClient final : TPreparedPropertyWrite
		{
			TComponentRef<C> Target;
			std::wstring Service, Topic;
			TDdeConnectMode Mode;
			TDdeTextFormat TextFormat;
			bool Format, Reconnect, Reformat;

			static void Validate(std::span<const TPropertyValue> V)
			{
				for (int I : { 0, 1 })
				{
					const auto& S = std::get<std::wstring>(V[I]);
					if (S.size() > 255 || S.find(L'\0') != S.npos)
						throw std::invalid_argument("Invalid DDE link name.");
				}
				const auto M = std::get<std::int64_t>(V[2]);
				if (M < 0 || M > 1)
					throw std::invalid_argument("Invalid DDE connection mode.");
				const auto F = std::get<std::int64_t>(V[4]);
				if (F < 0 || F > 1)
					throw std::invalid_argument("Invalid DDE text format.");
			}

			TClient(C& O, std::span<const TPropertyValue> V)
				: Target(O)
				, Service(std::get<std::wstring>(V[0]))
				, Topic(std::get<std::wstring>(V[1]))
				, Mode(static_cast<TDdeConnectMode>(std::get<std::int64_t>(V[2])))
				, TextFormat(static_cast<TDdeTextFormat>(std::get<std::int64_t>(V[4])))
				, Format(std::get<bool>(V[3]))
				, Reconnect(Service != O.Service_ || Topic != O.Topic_ || Mode != O.Mode_ || TextFormat != O.TextFormat_)
				, Reformat(Format != O.Format_)
			{
				Validate(V);
			}

			bool IsCurrent() const override
			{
				return bool(Target);
			}

			void Publish() noexcept override
			{
				auto& O = *Target.Get();
				O.Service_.swap(Service);
				O.Topic_.swap(Topic);
				O.Mode_ = Mode;
				O.TextFormat_ = TextFormat;
				O.Format_ = Format;
			}

			void Complete() override
			{
				auto& O = *Target.Get();
				if (!O.Manager_ || !O.IsApplicationReady())
					return;
				if (Reconnect)
					O.Reconnect();
				else if (Reformat)
				{
					const auto Items = O.Manager_->ClientItems;
					for (auto R : Items)
						if (R && R.Get()->Conv_.Get() == Target.Get())
							O.Manager_->Refresh(*R.Get());
				}
			}
		};

		template<class O, class T, auto Member>
		struct TField final : TPreparedPropertyWrite
		{
			TComponentRef<O> Target;
			T Next;

			TField(O& Owner, T V)
				: Target(Owner)
				, Next(std::move(V))
			{
			}

			bool IsCurrent() const override
			{
				return bool(Target);
			}

			void Publish() noexcept override
			{
				std::swap(Target.Get()->*Member, Next);
			}

			void Complete() override
			{
				auto& Item = *Target.Get();
				if (!Item.Manager_ || !Item.IsApplicationReady())
					return;
				if constexpr (std::is_same_v<O, TDdeClientItem>)
				{
					Item.Manager_->Advise(Item, false);
					Item.Manager_->Advise(Item, true);
				}
				else if constexpr (std::is_same_v<T, TStringList>)
				{
					Item.Change_.Invoke();
					if (Target)
						Item.Manager_->Publish(Item);
				}
			}
		};

		template<class O, class T, auto Field>
		static std::unique_ptr<TPreparedPropertyWrite> Value(TComponent& Receiver, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			return std::make_unique<TField<O, T, Field>>(DescriptorReceiver<O>(Receiver), std::get<T>(V.front()));
		}

		template<class T>
		static TComponentRef<T> Read(const TPropertyValue& V)
		{
			const auto Ref = std::get<TComponentRef<TComponent>>(V);
			if (!Ref.GetIdentity())
				return {};
			if (auto* P = Ref.Get(); P && P->GetClassIdentity().IsA(T::StaticIdentity()))
				return TComponentRef<T>(static_cast<T&>(*P));
			throw std::invalid_argument("Invalid DDE conversation reference.");
		}

		template<class O, class T, auto Field, auto Getter, auto Setter>
		static TPropertyDescriptor Link(std::string_view Name)
		{
			return { Name, TValueKind::ComponentReference,
				[](const TComponent& C) -> TPropertyValue
				{
					return TComponentRef<TComponent>((DescriptorReceiver<O>(C).*Getter)());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					(DescriptorReceiver<O>(C).*Setter)(Read<T>(V));
				},
				&T::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& C)
				{
					(void)DescriptorReceiver<O>(C);
				},
				{}, {}, TReferenceLoadPhase::References, nullptr,
				[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto R = Read<T>(V.front());
					if (R)
						C.CheckRelationship(*R.Get());
					return std::make_unique<TField<O, TComponentRef<T>, Field>>(DescriptorReceiver<O>(C), R);
				},
				{}, TReferenceDeletion::Clear };
		}
	};
} // namespace Detail

const TClassIdentity& TDdeClientConv::StaticIdentity()
{
	static const TClassIdentity Id("TDdeClientConv", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TDdeClientConv::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TDdeServerConv::StaticIdentity()
{
	static const TClassIdentity Id("TDdeServerConv", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TDdeServerConv::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TDdeClientItem::StaticIdentity()
{
	static const TClassIdentity Id("TDdeClientItem", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TDdeClientItem::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassIdentity& TDdeServerItem::StaticIdentity()
{
	static const TClassIdentity Id("TDdeServerItem", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& TDdeServerItem::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TDdeClientConv::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TDdeClientConv;
		using W = Detail::TDdeWrite::TClient;
		constexpr auto P = TPropertyRole::PersistentValue;
		constexpr std::array<std::string_view, 5> Keys{ "DdeService", "DdeTopic", "ConnectMode", "FormatChars", "TextFormat" };
		const std::array<TPropertyChoice, 2> Formats{ { { 0LL, L"Ansi" }, { 1LL, L"Unicode" } } };
		const std::array<TPropertyChoice, 2> Modes{ { { 0LL, L"Automatic" }, { 1LL, L"Manual" } } };
		const auto Check = [](TComponent& O)
		{
			(void)Detail::DescriptorReceiver<C>(O);
		};
		const TPropertyGroupDescriptor Group(
			"Connection", Keys, W::Validate,
			[](TComponent& O, std::span<const TPropertyValue> V)
			{
				W Write(Detail::DescriptorReceiver<C>(O), V);
				Write.Publish();
				Write.Complete();
			},
			Check, nullptr, TPropertyGroupLoadPhase::Ordinary,
			[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<W>(Detail::DescriptorReceiver<C>(O), V);
			});
		return TClassDescriptor(StaticIdentity(), &TComponent::StaticClass(),
			{ MakeProperty<C, std::wstring, &C::GetDdeService, &C::SetDdeService>(Keys[0], nullptr, P),
				MakeProperty<C, std::wstring, &C::GetDdeTopic, &C::SetDdeTopic>(Keys[1], nullptr, P),
				TPropertyDescriptor(
					Keys[2], TValueKind::Integer,
					[](const TComponent& O) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).Mode_);
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetConnectMode(static_cast<TDdeConnectMode>(std::get<std::int64_t>(V)));
					},
					nullptr, P, nullptr, nullptr, Check, {}, Modes),
				MakeProperty<C, bool, &C::GetFormatChars, &C::SetFormatChars>(Keys[3], nullptr, P),
				TPropertyDescriptor(
					Keys[4], TValueKind::Integer,
					[](const TComponent& O) -> TPropertyValue
					{
						return static_cast<std::int64_t>(Detail::DescriptorReceiver<C>(O).TextFormat_);
					},
					[](TComponent& O, const TPropertyValue& V)
					{
						Detail::DescriptorReceiver<C>(O).SetTextFormat(static_cast<TDdeTextFormat>(std::get<std::int64_t>(V)));
					},
					nullptr, P, nullptr, nullptr, Check, {}, Formats) },
			{ MakeEvent<C, &C::GetOnOpen>("OnOpen", L"The conversation connected.").WithCategory(TPropertyCategory::Behavior),
				MakeEvent<C, &C::GetOnClose>("OnClose", L"The conversation closed.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete,
			{ { Keys[0], std::wstring{} }, { Keys[1], std::wstring{} }, { Keys[2], 0LL }, { Keys[3], false }, { Keys[4], 0LL } }, { Group });
	}();
	return Type;
}

const TClassDescriptor& TDdeServerConv::StaticClass()
{
	using C = TDdeServerConv;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(), {},
		{ MakeEvent<C, &C::GetOnOpen>("OnOpen", L"A client connected to the topic.").WithCategory(TPropertyCategory::Behavior),
			MakeEvent<C, &C::GetOnClose>("OnClose", L"A client disconnected.").WithCategory(TPropertyCategory::Behavior),
			MakeEvent<C, &C::GetOnExecuteMacro>("OnExecuteMacro", L"Handle the command lines supplied by the client.")
				.WithCategory(TPropertyCategory::Action) },
		TClassConstruction::Concrete);
	return Type;
}

const TClassDescriptor& TDdeClientItem::StaticClass()
{
	using C = TDdeClientItem;
	using W = Detail::TDdeWrite;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ W::Link<C, TDdeClientConv, &C::Conv_, &C::GetDdeConv, &C::SetDdeConv>("DdeConv"),
			MakeProperty<C, std::wstring, &C::GetDdeItem, &C::SetDdeItem>(
				"DdeItem", nullptr, TPropertyRole::PersistentValue, nullptr, L"The server item to advise.", {}, W::Value<C, std::wstring, &C::Item_>)
				.WithCategory(TPropertyCategory::Data),
			MakeReadOnlyProperty<C, std::wstring, &C::GetText>("Text").WithCategory(TPropertyCategory::Appearance),
			MakeReadOnlyProperty<C, TStringList, &C::GetLines>("Lines")
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)) },
		{ MakeEvent<C, &C::GetOnChange>("OnChange", L"The server supplied updated item text.").WithCategory(TPropertyCategory::Behavior) },
		TClassConstruction::Concrete, { { "DdeConv", TComponentRef<TComponent>{} }, { "DdeItem", std::wstring{} } });
	return Type;
}

const TClassDescriptor& TDdeServerItem::StaticClass()
{
	using C = TDdeServerItem;
	using W = Detail::TDdeWrite;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ W::Link<C, TDdeServerConv, &C::Conv_, &C::GetServerConv, &C::SetServerConv>("ServerConv"),
			MakeProperty<C, TStringList, &C::GetLines, &C::SetLines>(
				"Lines", nullptr, TPropertyRole::PersistentValue, nullptr, L"Text supplied to clients.", {}, W::Value<C, TStringList, &C::Lines_>)
				.WithCategory(TPropertyCategory::Appearance)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
			MakeProperty<C, std::wstring, &C::GetText, &C::SetText>("Text").WithCategory(TPropertyCategory::Appearance) },
		{ MakeEvent<C, &C::GetOnChange>("OnChange", L"The item's text changed.").WithCategory(TPropertyCategory::Behavior),
			MakeEvent<C, &C::GetOnPokeData>("OnPokeData", L"The client supplied item data.").WithCategory(TPropertyCategory::Action) },
		TClassConstruction::Concrete, { { "ServerConv", TComponentRef<TComponent>{} }, { "Lines", TStringList{} } });
	return Type;
}

void TCompiledFormWrites::Connection(TDdeClientConv& Control, const std::wstring& DdeService, const std::wstring& DdeTopic, std::int64_t ConnectMode,
	bool FormatChars, std::int64_t TextFormat)
{
	using namespace Detail;
	const std::array<TPropertyValue, 5> Values{ DdeService, DdeTopic, ConnectMode, FormatChars, TextFormat };
	TDdeWrite::TClient Write(Control, Values);
	Write.Publish();
	Write.Complete();
}
