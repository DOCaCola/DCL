struct TAccessibleComboActivity
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleComboActivity* Active = nullptr;

	struct TProperty
	{
		VARIANT Last{};
		std::uint64_t Raises = 0, EqualEffective = 0, Repeated = 0;

		~TProperty()
		{
			VariantClear(&Last);
		}
	};

	std::map<std::pair<std::size_t, std::string_view>, std::uint64_t> Events;
	std::map<std::tuple<std::size_t, std::uint64_t, TAccessiblePartId, PROPERTYID>, TProperty> Properties;
	A::TObserver Previous = nullptr;
	HWND Main = nullptr, Popup = nullptr, Editor = nullptr;
	std::size_t Rows = 0;
	bool Error = false, Finished = false;
	std::mutex Mutex;

	TAccessibleComboActivity()
	{
		Active = this;
		Previous = A::Observe(Observe);
	}

	~TAccessibleComboActivity()
	{
		Finish();
	}

	void Select(TComboBox& C)
	{
		COMBOBOXINFO Info{ sizeof(Info) };
		if (!GetComboBoxInfo(C.GetHandle(), &Info))
			throw std::runtime_error("Popup counting window identities.");
		Main = C.GetHandle();
		Popup = Info.hwndList;
		Editor = Info.hwndItem;
		Rows = C.GetItemCount();
	}

	static bool Equal(const VARIANT& Left, const VARIANT& Right)
	{
		if (Left.vt != Right.vt)
			return false;
		switch (Left.vt)
		{
			case VT_EMPTY:
				return true;
			case VT_BOOL:
				return Left.boolVal == Right.boolVal;
			case VT_I4:
				return Left.lVal == Right.lVal;
			case VT_R8:
				return Left.dblVal == Right.dblVal;
			case VT_BSTR:
				return std::wstring_view(Left.bstrVal, SysStringLen(Left.bstrVal)) == std::wstring_view(Right.bstrVal, SysStringLen(Right.bstrVal));
			case VT_ARRAY | VT_R8:
				for (LONG I = 0; I < 4; ++I)
				{
					double L = 0, R = 0;
					if (FAILED(SafeArrayGetElement(Left.parray, &I, &L)) || FAILED(SafeArrayGetElement(Right.parray, &I, &R)))
						throw std::runtime_error("Popup counting bounds read.");
					if (L != R)
						return false;
				}
				return true;
			default:
				throw std::runtime_error("Popup counting property type.");
		}
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Active;
		if (S.Main && (O.Window == S.Main || O.Window == S.Popup || O.Window == S.Editor))
			try
			{
				std::lock_guard Lock(S.Mutex);
				++S.Events[{ S.Rows, O.Event }];
				if (std::string_view(O.Event) == "property-raise")
				{
					if (!O.PreviousValue || !O.NextValue)
						throw std::runtime_error("Popup counting effective values missing.");
					auto& P = S.Properties[{ S.Rows, O.Presentation, O.Part, static_cast<PROPERTYID>(O.Result) }];
					if (Equal(*O.PreviousValue, *O.NextValue))
						++P.EqualEffective;
					if (P.Raises && Equal(P.Last, *O.NextValue))
						++P.Repeated;
					++P.Raises;
					if (FAILED(VariantCopy(&P.Last, O.NextValue)))
						throw std::runtime_error("Popup counting previous value copy.");
				}
			}
			catch (...)
			{
				std::lock_guard Lock(S.Mutex);
				S.Error = true;
			}
		if (S.Previous)
			S.Previous(O);
	}

	void Finish() noexcept
	{
		if (Finished)
			return;
		Finished = true;
		A::Observe(Previous);
		Active = nullptr;
		std::lock_guard Lock(Mutex);
		std::uint64_t EqualEffective = 0, Repeated = 0, Total = 0;
		for (const auto& [Key, Count] : Events)
			std::printf("ACCESSIBILITY_COMBO_ACTIVITY rows=%zu event=%.*s count=%llu\n", Key.first, static_cast<int>(Key.second.size()),
				Key.second.data(), static_cast<unsigned long long>(Count));
		for (const auto& [Key, P] : Properties)
		{
			const auto& [Count, Presentation, Part, Property] = Key;
			std::printf(
				"ACCESSIBILITY_COMBO_PROPERTY rows=%zu presentation=%llu part=%llu property=%d raises=%llu equal_effective=%llu repeated_last_raise=%llu\n",
				Count, static_cast<unsigned long long>(Presentation), static_cast<unsigned long long>(Part), Property,
				static_cast<unsigned long long>(P.Raises), static_cast<unsigned long long>(P.EqualEffective),
				static_cast<unsigned long long>(P.Repeated));
			Total += P.Raises;
			EqualEffective += P.EqualEffective;
			Repeated += P.Repeated;
		}
		std::printf("ACCESSIBILITY_COMBO_ACTIVITY_TOTAL raises=%llu equal_effective=%llu repeated_last_raise=%llu observer_error=%d\n",
			static_cast<unsigned long long>(Total), static_cast<unsigned long long>(EqualEffective), static_cast<unsigned long long>(Repeated),
			Error);
		CHECK(!Error && EqualEffective == 0 && Repeated == 0);
	}
};
