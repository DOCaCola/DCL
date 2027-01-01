void TDataGridValue::SetFloat(double V)
{
	if (!std::isfinite(V))
		throw std::invalid_argument("A grid number must be finite.");
	Value_ = V;
}

void TDataGridValue::SetTime(std::chrono::milliseconds V)
{
	if (V.count() < 0 || V >= std::chrono::hours(24))
		throw std::out_of_range("A grid time must be within one day.");
	Value_ = V;
}

namespace
{
	template<class T>
	int CompareGridValues(const T& A, const T& B)
	{
		if constexpr (std::is_same_v<T, std::wstring_view>)
		{
			const int Result = CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, A.data(), static_cast<int>(A.size()), B.data(),
				static_cast<int>(B.size()), nullptr, nullptr, 0);
			if (!Result)
				throw std::system_error(GetLastError(), std::system_category(), "Compare grid text");
			return Result - CSTR_EQUAL;
		}
		else if constexpr (std::is_same_v<T, TDecimal>)
			return CompareGridValues(A.GetCoefficient(), B.GetCoefficient());
		else
			return (A > B) - (A < B);
	}
}

int TDataGridValue::Compare(const TDataGridValue& Other) const
{
	if (IsEmpty() || Other.IsEmpty())
		return int(Other.IsEmpty()) - int(IsEmpty());
	if (GetKind() != Other.GetKind())
		throw std::invalid_argument("Cannot compare grid values of different kinds.");
	return std::visit(
		[&](const auto& A) -> int
		{
			using T = std::decay_t<decltype(A)>;
			if constexpr (std::is_same_v<T, TText>)
				return CompareGridValues(GetText(), Other.GetText());
			else
				return CompareGridValues(A, std::get<T>(Other.Value_));
		},
		Value_);
}

namespace
{
	// Only the formats used in this paint pass need the user's number settings.
	struct TGridNumberStyle
	{
		wchar_t Decimal[16], Thousands[16], Symbol[32];
		UINT Digits, Leading, Grouping = 0, Negative, Positive = 0;

		explicit TGridNumberStyle(bool Currency)
		{
			const auto Text = [](LCTYPE Type, auto& Buffer)
			{
				if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, Type, Buffer, static_cast<int>(std::size(Buffer))))
					throw std::system_error(GetLastError(), std::system_category(), "Read number format");
			};
			const auto Number = [](LCTYPE Type)
			{
				DWORD Result;
				if (!GetLocaleInfoEx(
						LOCALE_NAME_USER_DEFAULT, Type | LOCALE_RETURN_NUMBER, reinterpret_cast<wchar_t*>(&Result), sizeof(Result) / sizeof(wchar_t)))
					throw std::system_error(GetLastError(), std::system_category(), "Read numeric setting");
				return Result;
			};
			Digits = Number(Currency ? LOCALE_ICURRDIGITS : LOCALE_IDIGITS);
			Leading = Number(LOCALE_ILZERO);
			Negative = Number(Currency ? LOCALE_INEGCURR : LOCALE_INEGNUMBER);
			Text(Currency ? LOCALE_SMONDECIMALSEP : LOCALE_SDECIMAL, Decimal);
			Text(Currency ? LOCALE_SMONTHOUSANDSEP : LOCALE_STHOUSAND, Thousands);
			wchar_t Groups[32];
			Text(Currency ? LOCALE_SMONGROUPING : LOCALE_SGROUPING, Groups);
			const std::wstring_view Pattern(Groups);
			for (auto C : Pattern)
				if (C >= L'1' && C <= L'9')
					Grouping = Grouping * 10 + static_cast<UINT>(C - L'0');
			if (!Pattern.ends_with(L'0'))
				Grouping *= 10;
			if (Currency)
			{
				Positive = Number(LOCALE_ICURRENCY);
				Text(LOCALE_SCURRENCY, Symbol);
			}
		}
	};

	class TGridFormatter
	{
	public:
		std::wstring_view Display(const TDataGridColumn& Column, const TDataGridValue& V)
		{
			if (V.IsEmpty())
				return {};
			if (Column.Kind != V.GetKind())
				throw std::invalid_argument("Grid source value does not match the column kind.");
			using K = TDataGridColumnKind;
			switch (Column.Kind)
			{
				case K::Text:
					return V.GetText();
				case K::Integer:
					if (Column.Presentation == TDataGridPresentation::Color && Column.Format.empty())
					{
						const auto Color = static_cast<COLORREF>(V.GetInteger());
						wchar_t Hex[8];
						swprintf_s(Hex, L"#%02X%02X%02X", unsigned(GetRValue(Color)), unsigned(GetGValue(Color)), unsigned(GetBValue(Color)));
						Buffer = Hex;
						return Buffer;
					}
					return Numeric(Column, std::to_wstring(V.GetInteger()));
				case K::Float:
				{
					// The locale functions require an ungrouped decimal without an exponent.
					char Digits[768];
					const auto End = std::to_chars(Digits, Digits + sizeof(Digits), V.GetFloat(), std::chars_format::fixed);
					if (End.ec != std::errc{})
						throw std::system_error(std::make_error_code(End.ec), "Format grid number");
					return Numeric(Column, std::wstring(Digits, End.ptr));
				}
				case K::Currency:
					return Numeric(Column, V.GetCurrency().ToString());
				case K::Date:
				case K::Time:
				case K::DateTime:
					return Temporal(Column, V);
			}
			throw std::invalid_argument("Invalid grid column kind.");
		}

	private:
		std::optional<TGridNumberStyle> Numbers, Money;
		std::wstring Buffer;

		template<class F>
		void Append(F Format)
		{
			const auto Offset = Buffer.size();
			Buffer.resize(Offset + 64);
			int Count = Format(Buffer.data() + Offset, 64);
			if (!Count && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
			{
				const int Size = Format(nullptr, 0);
				if (Size > 0)
				{
					Buffer.resize(Offset + Size);
					Count = Format(Buffer.data() + Offset, Size);
				}
			}
			if (!Count)
				throw std::system_error(GetLastError(), std::system_category(), "Format grid value");
			Buffer.resize(Offset + Count - 1);
		}

		std::wstring_view Numeric(const TDataGridColumn& Column, const std::wstring& Value)
		{
			const auto& F = Column.Format;
			const bool Currency = F.empty() ? Column.Kind == TDataGridColumnKind::Currency : F.front() == L'C';
			auto& Style = Currency ? Money : Numbers;
			if (!Style)
				Style.emplace(Currency);
			auto& S = *Style;
			const UINT Places = F.size() == 2                              ? static_cast<UINT>(F[1] - L'0')
				: F.empty() && Column.Kind == TDataGridColumnKind::Integer ? 0
																		   : S.Digits;
			Buffer.clear();
			if (Currency)
			{
				CURRENCYFMTW Format{ Places, S.Leading, S.Grouping, S.Decimal, S.Thousands, S.Negative, S.Positive, S.Symbol };
				Append(
					[&](wchar_t* Out, int Size)
					{
						return GetCurrencyFormatEx(LOCALE_NAME_USER_DEFAULT, 0, Value.c_str(), &Format, Out, Size);
					});
			}
			else
			{
				NUMBERFMTW Format{ Places, S.Leading, F.starts_with(L'F') ? 0u : S.Grouping, S.Decimal, S.Thousands, S.Negative };
				Append(
					[&](wchar_t* Out, int Size)
					{
						return GetNumberFormatEx(LOCALE_NAME_USER_DEFAULT, 0, Value.c_str(), &Format, Out, Size);
					});
			}
			return Buffer;
		}

		std::wstring_view Temporal(const TDataGridColumn& Column, const TDataGridValue& V)
		{
			using K = TDataGridColumnKind;
			SYSTEMTIME Time{};
			if (Column.Kind != K::Time)
			{
				const auto Date = Column.Kind == K::Date ? V.GetDate() : V.GetDateTime().GetDate();
				Time.wYear = WORD(Date.GetYear());
				Time.wMonth = WORD(Date.GetMonth());
				Time.wDay = WORD(Date.GetDay());
			}
			if (Column.Kind == K::Time)
			{
				const std::chrono::hh_mm_ss T(V.GetTime());
				Time.wHour = WORD(T.hours().count());
				Time.wMinute = WORD(T.minutes().count());
				Time.wSecond = WORD(T.seconds().count());
			}
			else if (Column.Kind == K::DateTime)
			{
				const auto Stamp = V.GetDateTime();
				Time.wHour = WORD(Stamp.GetHour());
				Time.wMinute = WORD(Stamp.GetMinute());
				Time.wSecond = WORD(Stamp.GetSecond());
			}
			const auto& Pattern = Column.Format;
			const auto Split = Pattern.find(L'|');
			Buffer.clear();
			if (Column.Kind != K::Time)
			{
				const auto Prefix = Column.Kind == K::DateTime ? Pattern.substr(0, Split) : std::wstring{};
				const auto& Format = Column.Kind == K::DateTime ? Prefix : Pattern;
				Append(
					[&](wchar_t* Out, int Size)
					{
						return GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &Time, Format.empty() ? nullptr : Format.c_str(), Out, Size, nullptr);
					});
			}
			if (Column.Kind != K::Date)
			{
				if (Column.Kind == K::DateTime)
					Buffer += L' ';
				const auto* Format = Pattern.c_str();
				if (Column.Kind == K::DateTime && Split != Pattern.npos)
					Format += Split + 1;
				Append(
					[&](wchar_t* Out, int Size)
					{
						return GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &Time, *Format ? Format : nullptr, Out, Size);
					});
			}
			return Buffer;
		}
	};
}
