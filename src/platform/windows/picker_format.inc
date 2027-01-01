namespace Detail
{
	enum class TPickerColumn
	{
		Year,
		Month,
		Day,
		Hour,
		Minute,
		Second,
		Period
	};

	struct TPickerFormat
	{
		struct TColumn
		{
			TPickerColumn Kind;
			std::wstring Pattern;
		};

		std::vector<TColumn> Columns;
		std::wstring Pattern;

		explicit TPickerFormat(bool Time, const std::wstring& Custom)
		{
			std::wstring Source = Custom;
			if (Source.empty())
			{
				const auto Type = Time ? LOCALE_SSHORTTIME : LOCALE_SSHORTDATE;
				const int Size = GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, Type, nullptr, 0);
				if (!Size)
					NativeError("Measure regional picker format");
				Source.resize(Size);
				if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, Type, Source.data(), Size))
					NativeError("Read regional picker format");
				Source.pop_back();
			}
			bool Quoted = false;
			for (std::size_t I = 0; I < Source.size();)
			{
				const wchar_t Ch = Source[I];
				if (Ch == L'\'')
				{
					Quoted = !Quoted;
					Pattern += Ch;
					++I;
					continue;
				}
				if (Quoted)
				{
					Pattern += Ch;
					++I;
					continue;
				}
				std::size_t End = I + 1;
				while (End < Source.size() && Source[End] == Ch)
					++End;
				const auto Run = Source.substr(I, End - I);
				auto Token = Run;
				std::optional<TPickerColumn> Column;
				const wchar_t Lower = static_cast<wchar_t>(towlower(Ch));
				if (!Time)
				{
					if (Lower == L'y')
					{
						Column = TPickerColumn::Year;
						Token.assign(Run.size(), L'y');
					}
					if (Lower == L'm')
					{
						Column = TPickerColumn::Month;
						Token.assign(Run.size(), L'M');
					}
					if (Lower == L'd')
					{
						Column = TPickerColumn::Day;
						Token.assign(Run.size(), L'd');
					}
				}
				else
				{
					if (Lower == L'h')
						Column = TPickerColumn::Hour;
					if (Lower == L'n' || Lower == L'm')
					{
						Column = TPickerColumn::Minute;
						Token.assign(Run.size(), L'm');
					}
					if (Lower == L's')
						Column = TPickerColumn::Second;
					if (Lower == L't')
						Column = TPickerColumn::Period;
					if (Lower == L'a')
					{
						for (const auto S : { std::wstring_view(L"am/pm"), std::wstring_view(L"ampm") })
						{
							if (Source.size() - I >= S.size() && !_wcsnicmp(Source.c_str() + I, S.data(), S.size()))
							{
								End = I + S.size();
								Token = L"tt";
								Column = TPickerColumn::Period;
								break;
							}
						}
					}
				}
				Pattern += Token;
				if (Column && std::ranges::find(Columns, *Column, &TColumn::Kind) == Columns.end())
					Columns.push_back({ *Column, Token });
				I = End;
			}
			if (Quoted || Columns.empty())
				throw std::invalid_argument("Picker format must contain a date or time field and balanced quotes.");
			if (Time && std::ranges::find(Columns, TPickerColumn::Period, &TColumn::Kind) == Columns.end() && !Custom.empty())
			{
				// In a 24-hour format the hour has no associated period column.
				for (auto& C : Columns)
					if (C.Kind == TPickerColumn::Hour)
						C.Pattern.assign(C.Pattern.size(), L'H');
				bool Literal = false;
				for (auto& C : Pattern)
				{
					if (C == L'\'')
						Literal = !Literal;
					else if (!Literal && C == L'h')
						C = L'H';
				}
			}
		}
	};
} // namespace Detail
