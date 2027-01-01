struct TPageSelectionSubtreeTrace
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static TPageSelectionSubtreeTrace* Current = nullptr;
	HWND Window;
	std::array<A::TObservation, 64> Values{};
	std::size_t Count = 0;
	bool Overflow = false;
	A::TObserver Previous = nullptr;

	explicit TPageSelectionSubtreeTrace(HWND Root)
		: Window(Root)
	{
		Current = this;
		Previous = A::Observe(Observe);
	}

	~TPageSelectionSubtreeTrace()
	{
		A::Observe(Previous);
		Current = nullptr;
		CHECK(!Overflow);
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		auto& S = *Current;
		if (std::string_view(O.Event) == "automation-raised" && O.Result == UIA_SelectionItem_ElementSelectedEventId &&
			(O.Window == S.Window || IsChild(S.Window, O.Window)))
		{
			if (S.Count < S.Values.size())
				S.Values[S.Count++] = O;
			else
				S.Overflow = true;
		}
		if (S.Previous)
			S.Previous(O);
	}

	void Print(const char* Phase, std::size_t Begin) const
	{
		std::printf("PAGES_SELECTED_DCL phase=%s begin=%zu end=%zu overflow=%d\n", Phase, Begin, Count, Overflow);
		for (auto I = Begin; I < Count; ++I)
		{
			const auto& O = Values[I];
			std::printf(
				"PAGES_SELECTED_DCL_ENTRY phase=%s hwnd=%p presentation=%llu part=%llu canonical=%p accessible=%p owner=%llu epoch=%llu tick=%llu hr=%08lx\n",
				Phase, O.Window, static_cast<unsigned long long>(O.Presentation), static_cast<unsigned long long>(O.Part), O.Canonical, O.Accessible,
				static_cast<unsigned long long>(O.OwnerIdentity), static_cast<unsigned long long>(O.SelectionEpoch),
				static_cast<unsigned long long>(O.Tick), static_cast<unsigned long>(O.Code));
		}
	}
};

template<bool Native>
struct TAccessiblePageSecondPublicationTag
{
};
