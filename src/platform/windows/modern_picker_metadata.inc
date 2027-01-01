namespace Detail
{
	struct TCalendarPickerAccess
	{
		template<class C>
		static TPropertyDescriptor FirstDayProperty()
		{
			return TModernControlAccess::WeekStartProperty<C, &C::FirstDayOfWeek_, &C::SetFirstDayOfWeek>("FirstDayOfWeek");
		}

		template<class C>
		static TEventDescriptor ViewEvent()
		{
			return MakeEvent<C, &C::GetOnChangeView>("OnChangeView", L"After switching between month, year and decade views.")
				.WithCategory(TPropertyCategory::Behavior);
		}

		struct TValues
		{
			TCivilPropertyValue Setting;
			int Min, Max;
			bool operator==(const TValues&) const = default;
		};

		static TValues Current(const TCustomCalendarControl& C)
		{
			return { C.Setting_, C.MinYear_, C.MaxYear_ };
		}

		template<bool Time>
		static TValues Decode(std::span<const TPropertyValue> V)
		{
			TValues Values{ std::get<TCivilPropertyValue>(V[0]), 1753, 9998 };
			if constexpr (Time)
			{
				if (!std::holds_alternative<TCivilAutomatic>(Values.Setting) && !std::holds_alternative<TCivilDateTime>(Values.Setting))
					throw std::invalid_argument("Time requires a civil timestamp or automatic time.");
			}
			else
			{
				ModernInteger<1753, 9998>(V[1]);
				ModernInteger<1753, 9998>(V[2]);
				Values.Min = static_cast<int>(std::get<std::int64_t>(V[1]));
				Values.Max = static_cast<int>(std::get<std::int64_t>(V[2]));
				if (Values.Min > Values.Max)
					throw std::invalid_argument("Minimum year exceeds maximum year.");
				if (const auto* Day = std::get_if<TCivilDate>(&Values.Setting))
				{
					if (Day->GetYear() < Values.Min || Day->GetYear() > Values.Max)
						throw std::out_of_range("Date exceeds calendar year limits.");
				}
				else if (!std::holds_alternative<TCivilAutomatic>(Values.Setting))
					throw std::invalid_argument("Date requires a civil day or automatic date.");
			}
			return Values;
		}

		template<bool Time>
		struct TWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TCustomCalendarControl> Owner;
			TValues Before, After;
			TCivilDateTime Effective;

			TWrite(TCustomCalendarControl& C, std::span<const TPropertyValue> V)
				: Owner(C)
				, Before(Current(C))
				, After(Decode<Time>(V))
				, Effective(C.Effective_)
			{
				if (std::holds_alternative<TCivilAutomatic>(After.Setting))
				{
					if (Before.Setting != After.Setting)
						Effective = LocalCivilSeed(C.GetMode());
					if (!Time && Effective.GetDate().GetYear() < After.Min)
						Effective = TCivilDateTime({ After.Min, 1, 1 });
					if (!Time && Effective.GetDate().GetYear() > After.Max)
						Effective = TCivilDateTime({ After.Max, 12, 31 });
				}
				else if constexpr (Time)
				{
					const auto T = std::get<TCivilDateTime>(After.Setting);
					Effective = TCivilDateTime({ 2000, 1, 1 }, T.GetHour(), T.GetMinute(), T.GetSecond(), T.GetMillisecond());
					After.Setting = Effective;
				}
				else
					Effective = TCivilDateTime(std::get<TCivilDate>(After.Setting));
			}

			bool IsCurrent() const override
			{
				return Owner && Current(*Owner.Get()) == Before;
			}

			void Publish() noexcept override
			{
				auto& C = *Owner.Get();
				C.MinYear_ = After.Min;
				C.MaxYear_ = After.Max;
				C.Setting_ = After.Setting;
				C.Effective_ = Effective;
			}

			void Complete() override
			{
				if (Owner)
					Owner.Get()->ValueChanged();
			}
		};

		template<class C, bool Time>
		static auto RangeGroup()
		{
			static constexpr std::array<std::string_view, 3> DateKeys{ "Date", "MinYear", "MaxYear" };
			static constexpr std::array<std::string_view, 1> TimeKeys{ "Time" };
			const std::span<const std::string_view> Keys =
				Time ? std::span<const std::string_view>(TimeKeys) : std::span<const std::string_view>(DateKeys);
			return PreparedControlGroup<TWrite<Time>, C>(Time ? "PickerTime" : "PickerRange", Keys,
				[](std::span<const TPropertyValue> V)
				{
					(void)Decode<Time>(V);
				});
		}

		template<class C, bool Time>
		static auto ValueProperty()
		{
			return TPropertyDescriptor(
				Time ? "Time" : "Date", TValueKind::Civil,
				[](const TComponent& O) -> TPropertyValue
				{
					return TCompiledFormReads::CalendarValue(DescriptorReceiver<C>(O));
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					auto& Ctl = DescriptorReceiver<C>(O);
					const std::array<TPropertyValue, 3> Values{ V, std::int64_t{ Ctl.MinYear_ }, std::int64_t{ Ctl.MaxYear_ } };
					TWrite<Time> Write(Ctl, Values);
					Write.Publish();
					Write.Complete();
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				Time ? L"Initial time of day or automatic local time." : L"Initial date or automatic local date.")
				.WithCompiledRead("Dcl::TCompiledFormReads::CalendarValue")
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::Civil));
		}

		template<class C, bool Min>
		static auto YearProperty()
		{
			return TPropertyDescriptor(
				Min ? "MinYear" : "MaxYear", TValueKind::Integer,
				[](const TComponent& O) -> TPropertyValue
				{
					const auto& V = DescriptorReceiver<C>(O);
					return std::int64_t{ Min ? V.MinYear_ : V.MaxYear_ };
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					auto& Ctl = DescriptorReceiver<C>(O);
					const auto Year = static_cast<int>(std::get<std::int64_t>(V));
					if constexpr (Min)
						Ctl.SetMinYear(Year);
					else
						Ctl.SetMaxYear(Year);
				},
				nullptr, TPropertyRole::PersistentValue, ModernInteger<1753, 9998>, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				Min ? L"First selectable year." : L"Last selectable year.");
		}

		template<class C>
		static auto FormatProperty(std::string_view Name)
		{
			return TModernControlAccess::Property<C, &TCustomPicker::Format_, &C::SetFormat>(Name,
				L"Display pattern. Empty uses the user's regional format.",
				[](const TPropertyValue& V)
				{
					(void)TPickerFormat(std::is_same_v<C, TTimePicker>, std::get<std::wstring>(V));
				},
				{});
		}
	};
} // namespace Detail

void TCompiledFormWrites::PickerRange(TCalendarView& Control, const TCivilPropertyValue& Date, std::int64_t MinYear, std::int64_t MaxYear)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ Date, MinYear, MaxYear };
	TCalendarPickerAccess::TWrite<false> Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::PickerRange(TDatePicker& Control, const TCivilPropertyValue& Date, std::int64_t MinYear, std::int64_t MaxYear)
{
	using namespace Detail;
	const std::array<TPropertyValue, 3> Values{ Date, MinYear, MaxYear };
	TCalendarPickerAccess::TWrite<false> Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::PickerTime(TTimePicker& Control, const TCivilPropertyValue& Time)
{
	using namespace Detail;
	const std::array<TPropertyValue, 1> Values{ Time };
	TCalendarPickerAccess::TWrite<true> Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

TCivilPropertyValue TCompiledFormReads::CalendarValue(const TCustomCalendarControl& Control)
{
	Control.GetContext().CheckThread();
	return Control.Setting_;
}
