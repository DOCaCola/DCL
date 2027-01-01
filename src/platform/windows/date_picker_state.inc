namespace Detail
{
	namespace
	{
		enum TPickerField : unsigned
		{
			PickerKind,
			PickerDateFormat,
			PickerFormat,
			PickerMode,
			PickerMin,
			PickerMax,
			PickerValue,
			PickerShow,
			PickerCheck,
			PickerParse,
			PickerFieldCount
		};

		constexpr std::array<std::string_view, PickerFieldCount> PickerFields{ "Kind", "DateFormat", "Format", "DateMode", "MinDate", "MaxDate",
			"DateTime", "ShowCheckBox", "Checked", "ParseInput" };

		struct TPickerOptions
		{
			TDateTimeKind Kind = TDateTimeKind::Date;
			TDateFormat DateFormat = TDateFormat::Short;
			TDateMode Mode = TDateMode::ComboBox;
			std::wstring Format;
			TCivilDate Min{ 1753, 1, 1 }, Max{ 9998, 12, 31 };
			TDateTimeSetting Value;
			bool Show = false, Checked = true, Parse = false;
			bool operator==(const TPickerOptions&) const = default;
		};

		struct TPickerFieldsShown
		{
			bool Day = false, Month = false, Year = false, Hour = false, Minute = false, Second = false, Meridiem = false;
		};

		TPickerFieldsShown PickerFormatFields(std::wstring_view Text)
		{
			TPickerFieldsShown Fields;
			bool Literal = false;
			for (std::size_t I = 0; I < Text.size();)
			{
				const auto C = Text[I++];
				if (!C)
					throw std::invalid_argument("Date format contains a null character.");
				if (C == L'\'')
				{
					if (I < Text.size() && Text[I] == C)
						++I;
					else
						Literal = !Literal;
					continue;
				}
				if (!Literal && C > 127)
				{
					WORD Category{};
					if (!GetStringTypeW(CT_CTYPE1, &C, 1, &Category))
						NativeError("Classify date format character");
					if (Category & C1_ALPHA)
						throw std::invalid_argument("Quote literal letters in the date format.");
				}
				if (Literal || !((C >= L'A' && C <= L'Z') || (C >= L'a' && C <= L'z')))
					continue;
				const auto Begin = I - 1;
				while (I < Text.size() && Text[I] == C)
					++I;
				const auto N = I - Begin;
				if (C == L'd' && N <= 4)
					Fields.Day = true;
				else if (C == L'M' && N <= 4)
					Fields.Month = true;
				else if (C == L'y' && (N == 2 || N == 4))
					Fields.Year = true;
				else if ((C == L'h' || C == L'H') && N <= 2)
					Fields.Hour = true;
				else if (C == L't' && N <= 2)
					Fields.Meridiem = true;
				else if (C == L'm' && N <= 2)
					Fields.Minute = true;
				else if (C == L's' && N <= 2)
					Fields.Second = true;
				else
					throw std::invalid_argument("Unsupported date format field. Quote literal letters.");
			}
			if (Literal)
				throw std::invalid_argument("Unclosed date format literal.");
			return Fields;
		}

		TCivilDateTime PickerClamp(TCivilDateTime Value, TCivilDate Min, TCivilDate Max)
		{
			if (Max < Min)
				throw std::invalid_argument("MinDate exceeds MaxDate.");
			return { std::clamp(Value.GetDate(), Min, Max), Value.GetHour(), Value.GetMinute(), Value.GetSecond(), Value.GetMillisecond() };
		}

		TCivilPropertyValue PickerCivil(const TDateTimeSetting& Setting)
		{
			if (const auto* V = std::get_if<TCivilDateTime>(&Setting))
				return *V;
			return TCivilAutomatic{};
		}

		TDateTimeSetting PickerSetting(const TCivilPropertyValue& Value)
		{
			if (const auto* V = std::get_if<TCivilDateTime>(&Value))
				return *V;
			if (std::holds_alternative<TCivilAutomatic>(Value))
				return TCivilAutomatic{};
			throw std::invalid_argument("DateTime requires auto or a complete date and time.");
		}

		void PickerAssign(TPickerOptions& O, std::size_t Field, const TPropertyValue& V)
		{
			switch (Field)
			{
				case PickerKind:
					O.Kind = static_cast<TDateTimeKind>(std::get<std::int64_t>(V));
					break;
				case PickerDateFormat:
					O.DateFormat = static_cast<TDateFormat>(std::get<std::int64_t>(V));
					break;
				case PickerFormat:
					O.Format = std::get<std::wstring>(V);
					break;
				case PickerMode:
					O.Mode = static_cast<TDateMode>(std::get<std::int64_t>(V));
					break;
				case PickerMin:
					O.Min = CivilDateBound(V);
					break;
				case PickerMax:
					O.Max = CivilDateBound(V);
					break;
				case PickerValue:
					O.Value = PickerSetting(std::get<TCivilPropertyValue>(V));
					break;
				case PickerShow:
					O.Show = std::get<bool>(V);
					break;
				case PickerParse:
					O.Parse = std::get<bool>(V);
					break;
				case PickerCheck:
					O.Checked = std::get<bool>(V);
					break;
				default:
					throw std::logic_error("Unknown date picker field.");
			}
		}

		void ValidatePicker(const TPickerOptions& O)
		{
			if (O.Kind != TDateTimeKind::Date && O.Kind != TDateTimeKind::Time)
				throw std::invalid_argument("Invalid picker kind.");
			if (O.DateFormat != TDateFormat::Long && O.DateFormat != TDateFormat::Short)
				throw std::invalid_argument("Invalid date format.");
			if (O.Mode != TDateMode::ComboBox && O.Mode != TDateMode::UpDown)
				throw std::invalid_argument("Invalid date mode.");
			(void)Utf8(O.Format);
			PickerFormatFields(O.Format);
			if (O.Max < O.Min)
				throw std::invalid_argument("MinDate exceeds MaxDate.");
			if (const auto* V = std::get_if<TCivilDateTime>(&O.Value); V && (V->GetDate() < O.Min || V->GetDate() > O.Max))
				throw std::invalid_argument("DateTime is outside MinDate and MaxDate.");
		}

		TPickerOptions PickerOptions(std::span<const TPropertyValue> V)
		{
			if (V.size() != PickerFields.size())
				throw std::invalid_argument("Incomplete date picker settings.");
			TPickerOptions O;
			for (std::size_t I = 0; I < V.size(); ++I)
				PickerAssign(O, I, V[I]);
			ValidatePicker(O);
			return O;
		}
	} // namespace

	struct TDatePickerState
	{
		TPickerOptions Options;
		std::optional<TCivilDateTime> Seed, Current;
		bool Checked = true, Dropped = false, FollowingSeed = true;
	};

	TCivilDateTime TDatePickerAccess::Effective(const TDateTimePicker& C)
	{
		auto& S = *C.Picker_;
		if (!S.Current)
		{
			if (const auto* V = std::get_if<TCivilDateTime>(&S.Options.Value))
				S.Current = *V;
			else
			{
				if (!S.Seed)
					S.Seed = LocalCivilSeed(C.GetMode());
				S.Current = PickerClamp(*S.Seed, S.Options.Min, S.Options.Max);
			}
		}
		return *S.Current;
	}
} // namespace Detail
