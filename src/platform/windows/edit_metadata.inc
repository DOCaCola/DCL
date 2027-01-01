namespace Detail
{
	struct TEditAccess::TWrite
	{
		template<class C, auto Member, class V, auto Notify = nullptr>
		struct TField final : TPreparedPropertyWrite
		{
			using F = std::remove_cvref_t<decltype(std::declval<C>().*Member)>;
			TComponentRef<C> Target;
			F Before, After;

			TField(C& Control, const V& Value)
				: Target(Control)
				, Before(Control.*Member)
				, After(static_cast<F>(Value))
			{
			}

			bool IsCurrent() const override
			{
				return Target && Target.Get()->*Member == Before;
			}

			void Publish() noexcept override
			{
				std::swap(Target.Get()->*Member, After);
			}

			void Complete() override
			{
				auto* Control = Target.Get();
				if (!Control || !Control->HandleAllocated())
					return;
				if constexpr (Notify != nullptr)
					(Control->*Notify)();
				else if constexpr (std::is_same_v<C, THotKey>)
					ProjectHotKey(*Control);
				else if constexpr (std::is_same_v<C, TCustomEditBox>)
				{
					ProjectReadOnly(*Control);
					ProjectTextHint(*Control);
					C::ProjectInput(*Control);
				}
				else if constexpr (std::is_same_v<C, TLabeledEdit> || std::is_same_v<C, TButtonedEdit>)
					Control->RefreshParts();
			}

			static std::unique_ptr<TPreparedPropertyWrite> Prepare(
				TComponent& Cmp, std::span<const TPropertyValue>, std::span<const TPropertyValue> Vals)
			{
				return std::make_unique<TField>(DescriptorReceiver<C>(Cmp), std::get<V>(Vals.front()));
			}
		};

		static std::unique_ptr<TPreparedPropertyWrite> PrepareHotKey(
			TComponent& Component, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			return std::make_unique<TField<THotKey, &THotKey::HotKey_, std::int64_t>>(
				DescriptorReceiver<THotKey>(Component), ParseHotKey(std::get<std::wstring>(V[0])));
		}

		struct TMasked final : TPreparedPropertyWrite
		{
			TComponentRef<TMaskEdit> Owner;
			std::wstring Before;
			std::unique_ptr<TMaskEdit::TMask> Mask;
			std::unique_ptr<TPreparedPropertyWrite> Caption;

			TMasked(TMaskEdit& C, std::span<const TPropertyValue> V)
				: Owner(C)
				, Before(C.Mask_->Source)
				, Mask(std::make_unique<TMaskEdit::TMask>(std::get<std::wstring>(V[0])))
				, Caption(TControlAccess::PrepareCaption(C, {}, V.subspan(1, 1)))
			{
			}

			bool IsCurrent() const override
			{
				return Owner && Owner.Get()->Mask_->Source == Before && Caption->IsCurrent();
			}

			void Publish() noexcept override
			{
				Owner.Get()->Mask_.swap(Mask);
				Caption->Publish();
			}

			void Complete() override
			{
				Caption->Complete();
				if (Owner)
				{
					TCustomEditBox::ProjectInput(*Owner.Get());
					Owner.Get()->RefreshText();
				}
			}
		};

		static void ValidateMask(std::span<const TPropertyValue> V)
		{
			TMaskPattern(std::get<std::wstring>(V[0])).Format(std::get<std::wstring>(V[1]));
		}

		static void ValidateDomain(std::span<const TPropertyValue> V)
		{
			const auto& Items = std::get<TStringList>(V[0]);
			const auto Index = std::get<std::int64_t>(V[1]);
			for (const auto& Item : Items.GetValues())
				if (Item.find_first_of(L"\r\n") != Item.npos || Item.find(wchar_t{}) != Item.npos)
					throw std::invalid_argument("Domain spin items must be single-line strings.");
			if (Items.GetCount() > INT_MAX || Index < -1 || Index >= static_cast<std::int64_t>(Items.GetCount()))
				throw std::out_of_range("Domain spin index is outside the item list.");
		}

		struct TDomain final : TPreparedPropertyWrite
		{
			TComponentRef<TDomainUpDown> Owner;
			TStringList Old, Items;
			int Before, Index;

			TDomain(TDomainUpDown& C, std::span<const TPropertyValue> V)
				: Owner(C)
				, Old(C.Items_)
				, Items(std::get<TStringList>(V[0]))
				, Before(C.Index_)
				, Index(static_cast<int>(std::get<std::int64_t>(V[1])))
			{
			}

			bool IsCurrent() const override
			{
				return Owner && Before == Owner.Get()->Index_ && Old == Owner.Get()->Items_;
			}

			void Publish() noexcept override
			{
				Owner.Get()->Index_ = Index;
				Owner.Get()->Items_ = Items;
			}

			void Complete() override
			{
				if (Owner)
					Owner.Get()->RefreshText();
			}
		};

		struct TNumbers
		{
			unsigned Scale;
			std::int64_t Min, Max, Increment, Value;

			explicit TNumbers(const TNumericUpDown& C)
				: Scale(C.Scale_)
				, Min(C.Min_)
				, Max(C.Max_)
				, Increment(C.Increment_)
				, Value(C.Value_)
			{
			}

			explicit TNumbers(std::span<const TPropertyValue> V)
			{
				const auto Places = std::get<std::int64_t>(V[0]);
				if (Places < 0 || Places > 9)
					throw std::out_of_range("Invalid decimal scale.");
				Scale = static_cast<unsigned>(Places);
				auto Read = [&](int I)
				{
					return TDecimal::Parse(std::get<std::wstring>(V[I])).Rescale(Scale).GetCoefficient();
				};
				Min = Read(1);
				Max = Read(2);
				Increment = Read(3);
				Value = Read(4);
				if (Min > Max || Value < Min || Value > Max)
					throw std::out_of_range("Invalid decimal spin range, increment or value.");
			}

			bool operator==(const TNumbers&) const = default;
		};

		static void PatchNumbers(std::span<const TPropertyValue>, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
		{
			const auto Places = std::get<std::int64_t>(V[0]);
			if (Places < 0 || Places > 9)
				throw std::out_of_range("Invalid decimal scale.");
			const auto Scale = static_cast<unsigned>(Places);
			const auto Has = [&](std::string_view Key)
			{
				return std::ranges::find(Keys, Key) != Keys.end();
			};
			const auto Read = [&](unsigned I)
			{
				return TDecimal::Parse(std::get<std::wstring>(V[I])).Rescale(Scale).GetCoefficient();
			};
			auto Low = Read(1), High = Read(2), Value = Read(4);
			if (Low > High)
			{
				if (Has("Minimum") && !Has("Maximum"))
					High = Low;
				else if (Has("Maximum") && !Has("Minimum"))
					Low = High;
				else
					throw std::out_of_range("Minimum exceeds maximum.");
			}
			if (!Has("Value"))
				Value = std::clamp(Value, Low, High);
			V[1] = TDecimal(Low, Scale).ToString();
			V[2] = TDecimal(High, Scale).ToString();
			V[3] = TDecimal(Read(3), Scale).ToString();
			V[4] = TDecimal(Value, Scale).ToString();
		}

		struct TDecimalWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TNumericUpDown> Owner;
			TNumbers Before, After;

			TDecimalWrite(TNumericUpDown& C, std::span<const TPropertyValue> V)
				: Owner(C)
				, Before(C)
				, After(V)
			{
			}

			bool IsCurrent() const override
			{
				return Owner && TNumbers(*Owner.Get()) == Before;
			}

			void Publish() noexcept override
			{
				auto& C = *Owner.Get();
				C.Scale_ = After.Scale;
				C.Min_ = After.Min;
				C.Max_ = After.Max;
				C.Increment_ = After.Increment;
				C.Value_ = After.Value;
			}

			void Complete() override
			{
				if (Owner)
					Owner.Get()->RefreshText();
			}
		};
	};
} // namespace Detail
