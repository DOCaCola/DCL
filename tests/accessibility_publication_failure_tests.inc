struct TAccessiblePublicationTrace
{
	using A = Detail::TNativeAccessibilityTestAccess;
	inline static A::TObserver Previous = nullptr;
	inline static HWND Window = nullptr;
	inline static HWND OtherWindow = nullptr;
	inline static std::array<A::TObservation, 1024> Values{};
	inline static std::size_t Count = 0;
	inline static bool Overflow = false;
	using TFilter = bool (*)(const A::TObservation&) noexcept;
	inline static TFilter Filter = nullptr;
	unsigned FailuresBefore = Failures;

	explicit TAccessiblePublicationTrace(HWND W, HWND Other = nullptr, TFilter Subscription = nullptr)
	{
		Window = W;
		OtherWindow = Other;
		Count = 0;
		Overflow = false;
		Filter = Subscription;
		Previous = A::Observe(Observe);
	}

	~TAccessiblePublicationTrace()
	{
		A::Observe(Previous);
		Window = OtherWindow = nullptr;
		if (Overflow || Failures != FailuresBefore)
			PrintState();
		CHECK(!Overflow);
	}

	static void Observe(const A::TObservation& O) noexcept
	{
		if ((O.Window == Window || (OtherWindow && O.Window == OtherWindow)) && (!Filter || Filter(O)))
		{
			if (Count < Values.size())
				Values[Count++] = O;
			else
				Overflow = true;
		}
		if (Previous)
			Previous(O);
	}

	static bool Automation(const A::TObservation& O) noexcept
	{
		return std::string_view(O.Event) == "automation-raise" || std::string_view(O.Event) == "automation-raised";
	}

	static std::span<const A::TObservation> Entries()
	{
		if (Overflow)
		{
			PrintState();
			throw std::runtime_error("Accessibility publication trace overflow.");
		}
		return { Values.data(), Count };
	}

	static void PrintState()
	{
		std::printf("ACCESSIBILITY_PUBLICATION_TRACE count=%zu capacity=%zu overflow=%d\n", Count, Values.size(), Overflow);
		for (std::size_t I = 0; I < Count; ++I)
		{
			const std::string_view Event = Values[I].Event;
			bool Printed = false;
			for (std::size_t J = 0; J < I; ++J)
				if (Event == Values[J].Event)
				{
					Printed = true;
					break;
				}
			if (Printed)
				continue;
			std::size_t Total = 0;
			for (std::size_t J = I; J < Count; ++J)
				if (Event == Values[J].Event)
					++Total;
			std::printf("ACCESSIBILITY_PUBLICATION_TRACE_EVENT event=%s count=%zu\n", Values[I].Event, Total);
		}
	}

	template<class ActualRange, class ExpectedRange>
	static bool Matches(const ActualRange& Actual, const ExpectedRange& Expected, const char* Consumer)
	{
		if (std::ranges::equal(Actual, Expected))
			return true;
		PrintState();
		const auto Print = [](const auto& Range)
		{
			for (const auto& Value : Range)
			{
				if constexpr (requires {
								  Value.first;
								  Value.second;
							  })
					std::printf("(%llu,%llu)", static_cast<unsigned long long>(Value.first), static_cast<unsigned long long>(Value.second));
				else
					std::printf("%llu,", static_cast<unsigned long long>(Value));
			}
		};
		std::printf("ACCESSIBILITY_PUBLICATION_VECTOR consumer=%s expected=", Consumer);
		Print(Expected);
		std::printf(" actual=");
		Print(Actual);
		std::puts("");
		return false;
	}
};

struct TAccessiblePublicationRecoveryTag
{
};

void AccessibilityPublicationRecovery()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	using F = A::TNotificationFault;
	TNativeFixtureLease<TAccessiblePublicationRecoveryTag> Fixture;
	auto& Root = *Fixture.Host();
	auto& Control = Root.Create<TMultipleSelectionFixture>();
	Control.Parent = &Root;
	Control.SetAccessibleName(TExplicitAccessibleText{ std::wstring(16, L'A') });
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Control);
	unsigned NotificationFailures = 0;
	bool ReadFailure = false, RaiseFailure = false;
	Fixture.App().GetOnDeferredFailure().BindRuntime(Root,
		[&](std::exception_ptr Error, TDeferredFailureSource Source)
		{
			++NotificationFailures;
			CHECK(Source == TDeferredFailureSource::ControlViews);
			try
			{
				std::rethrow_exception(Error);
			}
			catch (const std::bad_alloc&)
			{
				ReadFailure = true;
			}
			catch (const std::system_error&)
			{
				RaiseFailure = true;
			}
		});
	TAccessiblePublicationTrace Trace(Control.GetHandle());
	A::FailNotification(F::SnapshotRead, 1);
	Control.SetAccessibleName(TExplicitAccessibleText{ std::wstring(32, L'B') });
	CHECK(NotificationFailures == 1 && ReadFailure && !RaiseFailure);
	Control.SetAccessibleName(TExplicitAccessibleText{ std::wstring(64, L'C') });
	A::FailNotification(F::EventRaise);
	Control.SetAccessibleName(TExplicitAccessibleText{ std::wstring(80, L'D') });
	CHECK(NotificationFailures == 2 && RaiseFailure);
	Control.SetAccessibleName(TExplicitAccessibleText{ std::wstring(96, L'E') });
	A::FailNotification(F::None);
	std::vector<std::pair<std::uint64_t, std::uint64_t>> Operands;
	for (const auto& O : Trace.Entries())
		if (std::string_view(O.Event) == "property-raise" && O.Result == UIA_NamePropertyId)
			Operands.emplace_back(O.PreviousTextLength, O.NextTextLength);
	CHECK((Operands == std::vector<std::pair<std::uint64_t, std::uint64_t>>({ { 16, 64 }, { 64, 80 }, { 80, 96 } })));
	CHECK(!Trace.Overflow && Control.HandleAllocated() && !Fixture.App().GetLastException() && NotificationFailures == 2);
	Fixture.App().GetOnDeferredFailure().Clear();
	std::puts(
		"ACCESSIBILITY_PUBLICATION_RECOVERY partial_read_keeps_A=1 C_compares_A=1 raise_failure_keeps_D=1 E_compares_D=1 report_once=1 no_replay=1 view_kept=1");
}
