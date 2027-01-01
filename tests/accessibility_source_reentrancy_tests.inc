struct TAccessibleSourceActor
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TAccessibleSourceActor* Current = nullptr;
	A::TObserver Previous;
	HWND Window;
	std::string_view Event;
	std::optional<LRESULT> Property;
	std::function<void()> Action;
	bool Fired = false, Overflow = false;
	std::exception_ptr Error;

	struct TCount
	{
		const void* Provider = nullptr;
		unsigned Names = 0;
	};

	std::array<TCount, 16> Counts{};

	TAccessibleSourceActor(HWND W, std::string_view E, std::optional<LRESULT> P, std::function<void()> Call)
		: Previous(A::Observe(Observe))
		, Window(W)
		, Event(E)
		, Property(P)
		, Action(std::move(Call))
	{
		Current = this;
	}

	~TAccessibleSourceActor()
	{
		A::Observe(Previous);
		Current = nullptr;
	}

	unsigned Names(const void* Provider) const
	{
		const auto I = std::find_if(Counts.begin(), Counts.end(),
			[&](const auto& C)
			{
				return C.Provider == Provider;
			});
		return I == Counts.end() ? 0 : I->Names;
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Current;
		const std::string_view Event(O.Event);
		if (Event == "property-raised" && O.Result == UIA_NamePropertyId)
		{
			const auto I = std::find_if(S.Counts.begin(), S.Counts.end(),
				[&](const auto& C)
				{
					return C.Provider == O.Canonical || !C.Provider;
				});
			if (I == S.Counts.end())
				S.Overflow = true;
			else
			{
				I->Provider = O.Canonical;
				++I->Names;
			}
		}
		if (S.Previous)
			S.Previous(O);
		if (!S.Fired && O.Window == S.Window && !O.Part && Event == S.Event && (!S.Property || O.Result == *S.Property))
		{
			S.Fired = true;
			auto Action = std::move(S.Action);
			try
			{
				Action();
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
	}
};
