namespace Detail
{
	namespace
	{
		struct TBitButtonPreset
		{
			std::string_view Name;
			TButtonModalResult Result;
		};

		constexpr std::array BitButtonPresets{ TBitButtonPreset{ "Custom", TButtonModalResult::None },
			TBitButtonPreset{ "OK", TButtonModalResult::Accepted }, TBitButtonPreset{ "Cancel", TButtonModalResult::Cancelled },
			TBitButtonPreset{ "Help", TButtonModalResult::None }, TBitButtonPreset{ "Yes", TButtonModalResult::Yes },
			TBitButtonPreset{ "No", TButtonModalResult::No }, TBitButtonPreset{ "Close", TButtonModalResult::None },
			TBitButtonPreset{ "Abort", TButtonModalResult::AbortChoice }, TBitButtonPreset{ "Retry", TButtonModalResult::Retry },
			TBitButtonPreset{ "Ignore", TButtonModalResult::Ignore }, TBitButtonPreset{ "All", TButtonModalResult::All } };
		constexpr std::array<std::string_view, 4> ButtonLayouts{ "Left", "Right", "Top", "Bottom" };

		TBitButtonKind ParseBitKind(const TPropertyValue& V)
		{
			const auto& Name = std::get<std::string>(V);
			const auto It = std::find_if(BitButtonPresets.begin(), BitButtonPresets.end(),
				[&](const auto& Preset)
				{
					return Preset.Name == Name;
				});
			if (It == BitButtonPresets.end())
				throw std::invalid_argument("Unknown button kind.");
			return static_cast<TBitButtonKind>(It - BitButtonPresets.begin());
		}

		TButtonLayout ParseButtonLayout(const TPropertyValue& V)
		{
			const auto It = std::find(ButtonLayouts.begin(), ButtonLayouts.end(), std::get<std::string>(V));
			if (It == ButtonLayouts.end())
				throw std::invalid_argument("Unknown button content layout.");
			return static_cast<TButtonLayout>(It - ButtonLayouts.begin());
		}

		std::wstring ButtonResourceText(UINT Id)
		{
			HMODULE Module{};
			if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
					reinterpret_cast<LPCWSTR>(&BitButtonPresets), &Module))
				NativeError("Button caption resource module");
			const wchar_t* Text{};
			const int Count = LoadStringW(Module, Id, reinterpret_cast<LPWSTR>(&Text), 0);
			if (!Count)
				throw std::runtime_error("Button caption resource is missing.");
			return std::wstring(Text, static_cast<std::size_t>(Count));
		}

		std::wstring StockButtonCaption(TBitButtonKind Kind)
		{
			return Kind == TBitButtonKind::Custom ? std::wstring{} : ButtonResourceText(28300 + static_cast<UINT>(Kind));
		}

		constexpr std::array<std::string_view, 3> BitKindFields{ "Kind", "Caption", "ModalResult" };

		void ValidateBitPreset(std::span<const TPropertyValue> V)
		{
			(void)ParseBitKind(V[0]);
			(void)ParseButtonResult(std::get<std::string>(V[2]));
		}

		void PatchBitPreset(std::span<const TPropertyValue> Old, std::span<TPropertyValue> V, std::span<const std::string_view> Supplied)
		{
			const auto Has = [&](std::string_view Field)
			{
				return std::find(Supplied.begin(), Supplied.end(), Field) != Supplied.end();
			};
			if (!Has("Kind") || std::get<std::string>(Old[0]) == std::get<std::string>(V[0]))
				return;
			const auto Kind = ParseBitKind(V[0]);
			if (Kind != TBitButtonKind::Custom && !Has("Caption"))
				V[1] = std::wstring{};
			if (!Has("ModalResult"))
			{
				const auto Result = BitButtonPresets.at(static_cast<std::size_t>(Kind)).Result;
				V[2] = std::string(ButtonResults.at(static_cast<std::size_t>(Result)).Name);
			}
		}
	} // namespace

	struct TBitButtonAccess
	{
		static const std::wstring& LocalCaption(const TButtonControl& Button, const std::wstring& Authored)
		{
			if (Authored.empty() && Button.GetClassIdentity().IsA(TBitBtn::StaticIdentity()))
				return static_cast<const TBitBtn&>(Button).StockCaption_;
			return Authored;
		}

		static void Draw(TBitBtn&, const NMCUSTOMDRAW&);

		struct TPresetWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<TBitBtn> Target;
			TBitButtonKind Before, After;
			TButtonModalResult OldResult, Result;
			std::wstring Stock;
			std::unique_ptr<TPreparedPropertyWrite> Caption;

			TPresetWrite(TBitBtn& B, std::span<const TPropertyValue> V)
				: Target(B)
				, Before(B.Kind_)
				, After(ParseBitKind(V[0]))
				, OldResult(B.GetModalResult())
				, Result(ParseButtonResult(std::get<std::string>(V[2])))
				, Stock(StockButtonCaption(After))
				, Caption(TControlAccess::PrepareCaption(B, {}, V.subspan(1, 1)))
			{
			}

			bool IsCurrent() const override
			{
				return Target.Model() && Target.Model()->GetKind() == Before && Target.Model()->GetModalResult() == OldResult && Caption->IsCurrent();
			}

			void Publish() noexcept override
			{
				auto& B = *Target.Model();
				B.Kind_ = After;
				B.StockCaption_.swap(Stock);
				TButtonAccess::ModalResult(B) = Result;
				Caption->Publish();
			}

			void Complete() override
			{
				Caption->Complete();
				if (auto* B = Target.Get())
					B->Content_->Redraw();
			}
		};

		static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			return std::make_unique<TPresetWrite>(DescriptorReceiver<TBitBtn>(C), V);
		}

		static void Apply(TComponent& C, std::span<const TPropertyValue> V)
		{
			auto Write = Prepare(C, {}, V);
			if (!Write->IsCurrent())
				throw std::logic_error("Button preset was superseded.");
			TAccessiblePublicationBatch Batch(C.GetContext());
			Write->Publish();
			Write->Complete();
		}
	};
} // namespace Detail

TBitBtn::TBitBtn(TConstructionKey Key)
	: TButton(Key)
	, Content_(std::make_shared<Detail::TButtonContent>(*this))
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 80, 26 });
}

TBitButtonKind TBitBtn::GetKind() const
{
	GetContext().CheckThread();
	return Kind_;
}

void TBitBtn::SetKind(TBitButtonKind Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Value < TBitButtonKind::Custom || Value > TBitButtonKind::All)
		throw std::invalid_argument("Unknown button kind.");
	if (Value == Kind_)
		return;
	const auto& Preset = Detail::BitButtonPresets.at(static_cast<std::size_t>(Value));
	const auto& Result = Detail::ButtonResults.at(static_cast<std::size_t>(Preset.Result));
	const std::array<TPropertyValue, 3> Values{ std::string(Preset.Name),
		Value == TBitButtonKind::Custom ? std::wstring(GetLocalCaption()) : std::wstring{}, std::string(Result.Name) };
	Detail::TBitButtonAccess::Apply(*this, Values);
}

const std::wstring& TBitBtn::EffectiveCaption() const
{
	if (!GetAction().GetIdentity() && GetLocalCaption().empty())
		return StockCaption_;
	return TButtonControl::EffectiveCaption();
}

const TClassIdentity& TBitBtn::StaticIdentity()
{
	static const TClassIdentity I("TBitBtn", &TButton::StaticIdentity(),
		[]
		{
			auto Traits = TButton::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 80, 26 };
			return Traits;
		}());
	return I;
}

const TClassIdentity& TBitBtn::GetClassIdentity() const
{
	return StaticIdentity();
}

bool TBitBtn::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && reinterpret_cast<NMHDR*>(LParam)->code == NM_CUSTOMDRAW && GetStyle() != TButtonStyle::CommandLink &&
		!GetElevationRequired())
	{
		auto& Draw = *reinterpret_cast<NMCUSTOMDRAW*>(LParam);
		if (Draw.dwDrawStage == CDDS_PREPAINT)
		{
			Detail::TBitButtonAccess::Draw(*this, Draw);
			Result = CDRF_SKIPDEFAULT;
			return true;
		}
	}
	return TButton::ReflectedQuery(Message, WParam, LParam, Result);
}
