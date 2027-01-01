namespace Detail
{
	namespace
	{
		struct TButtonResultChoice
		{
			std::string_view Name;
			std::optional<TModalResult> Result;
		};

		constexpr std::array ButtonResults{ TButtonResultChoice{ "None", {} }, TButtonResultChoice{ "Accepted", TModalResult::Accepted },
			TButtonResultChoice{ "Cancelled", TModalResult::Cancelled }, TButtonResultChoice{ "Yes", TModalResult::Yes },
			TButtonResultChoice{ "No", TModalResult::No }, TButtonResultChoice{ "AbortChoice", TModalResult::AbortChoice },
			TButtonResultChoice{ "Retry", TModalResult::Retry }, TButtonResultChoice{ "Ignore", TModalResult::Ignore },
			TButtonResultChoice{ "All", TModalResult::All } };

		TButtonModalResult ParseButtonResult(std::string_view Name)
		{
			const auto Choice = std::find_if(ButtonResults.begin(), ButtonResults.end(),
				[&](const auto& Entry)
				{
					return Entry.Name == Name;
				});
			if (Choice == ButtonResults.end())
				throw std::invalid_argument("Unknown button modal result.");
			return static_cast<TButtonModalResult>(Choice - ButtonResults.begin());
		}
	} // namespace

	struct TButtonAccess::TModalResultWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TButton> Button;
		TButtonModalResult Before, After;

		TModalResultWrite(TButton& Target, TButtonModalResult Value)
			: Button(Target)
			, Before(Target.GetModalResult())
			, After(Value)
		{
		}

		bool IsCurrent() const override
		{
			return Button && Button.Get()->GetModalResult() == Before;
		}

		void Publish() noexcept override
		{
			ModalResult(*Button.Get()) = After;
		}

		void Complete() override
		{
		}
	};

	TPropertyDescriptor TButtonAccess::ModalResultDescriptor()
	{
		std::vector<TPropertyChoice> Choices;
		for (const auto& Entry : ButtonResults)
			Choices.push_back({ std::string(Entry.Name), Wide(Entry.Name) });
		return TPropertyDescriptor(
			"ModalResult", TValueKind::String,
			[](const TComponent& C) -> TPropertyValue
			{
				const auto Value = DescriptorReceiver<TButton>(C).GetModalResult();
				return std::string(ButtonResults.at(static_cast<std::size_t>(Value)).Name);
			},
			[](TComponent& C, const TPropertyValue& V)
			{
				DescriptorReceiver<TButton>(C).SetModalResult(ParseButtonResult(std::get<std::string>(V)));
			},
			nullptr, TPropertyRole::PersistentValue,
			[](const TPropertyValue& V)
			{
				(void)ParseButtonResult(std::get<std::string>(V));
			},
			nullptr,
			[](TComponent& C)
			{
				(void)DescriptorReceiver<TButton>(C);
			},
			L"Result returned by the active modal form after the button is activated.", Choices, TReferenceLoadPhase::References, nullptr,
			[](TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				return std::make_unique<TModalResultWrite>(DescriptorReceiver<TButton>(C), ParseButtonResult(std::get<std::string>(Values.front())));
			})
			.WithCompiledRead("Dcl::TCompiledFormReads::ModalResult")
			.WithCompiledWrite(TCompiledFormWrite::Operation)
			.WithCategory(TPropertyCategory::Behavior);
	}
} // namespace Detail

void TCompiledFormWrites::ModalResult(TButton& Button, const std::string& Name)
{
	Button.SetModalResult(Detail::ParseButtonResult(Name));
}

TButtonModalResult TButton::GetModalResult() const
{
	GetContext().CheckThread();
	return Detail::TButtonAccess::ModalResult(*this);
}

void TButton::SetModalResult(TButtonModalResult Value)
{
	CheckMutable();
	if (Value < TButtonModalResult::None || Value > TButtonModalResult::All)
		throw std::invalid_argument("Unknown button modal result.");
	Detail::TButtonAccess::ModalResult(*this) = Value;
}

std::string TCompiledFormReads::ModalResult(const TButton& C)
{
	return std::string(Detail::ButtonResults.at(static_cast<std::size_t>(C.GetModalResult())).Name);
}
