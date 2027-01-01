namespace Detail
{
	namespace
	{
		TCivilDate CivilDateBound(const TPropertyValue& Value)
		{
			const auto* Day = std::get_if<TCivilDate>(&std::get<TCivilPropertyValue>(Value));
			if (!Day)
				throw std::invalid_argument("The date bound requires an explicit date.");
			return *Day;
		}

		TCivilDateTime LocalCivilSeed(TCreationMode Mode)
		{
			if (Mode == TCreationMode::Design)
				return { { 2000, 1, 1 }, 12 };
			SYSTEMTIME S{};
			GetLocalTime(&S);
			const int Year = std::clamp<int>(S.wYear, 1753, 9998);
			if (Year != S.wYear)
				return { { Year, S.wYear < 1753 ? 1 : 12, S.wYear < 1753 ? 1 : 31 }, S.wHour, S.wMinute, S.wSecond, S.wMilliseconds };
			return { { Year, S.wMonth, S.wDay }, S.wHour, S.wMinute, S.wSecond, S.wMilliseconds };
		}

		SYSTEMTIME CivilSystemTime(TCivilDateTime V)
		{
			const auto D = V.GetDate();
			SYSTEMTIME S{};
			S.wYear = static_cast<WORD>(D.GetYear());
			S.wMonth = static_cast<WORD>(D.GetMonth());
			S.wDay = static_cast<WORD>(D.GetDay());
			S.wHour = static_cast<WORD>(V.GetHour());
			S.wMinute = static_cast<WORD>(V.GetMinute());
			S.wSecond = static_cast<WORD>(V.GetSecond());
			S.wMilliseconds = static_cast<WORD>(V.GetMillisecond());
			return S;
		}

		TCivilDate CivilNativeDay(const SYSTEMTIME& S)
		{
			return { S.wYear, S.wMonth, S.wDay };
		}
	} // namespace
} // namespace Detail
